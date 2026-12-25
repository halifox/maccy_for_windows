#include "UpdateChecker.h"

#include "Constants.h"
#include "Localization.h"

#include <winhttp.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <wrl/wrappers/corewrappers.h>

#include <chrono>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <string>
#include <string_view>
#include <utility>

namespace {

using namespace winrt::Windows::Data::Json;

constexpr wchar_t kGitHubHost[] = L"api.github.com";
constexpr wchar_t kGitHubLatestReleaseTarget[] =
    L"/repos/halifox/maccy_for_windows/releases/latest";
constexpr std::wstring_view kGitHubReleaseUrlPrefix =
    L"https://github.com/halifox/maccy_for_windows/releases/";
constexpr wchar_t kGitHubReleasePage[] =
    L"https://github.com/halifox/maccy_for_windows/releases/latest";
constexpr std::size_t kMaximumResponseBytes = 4 * 1024 * 1024;
constexpr int kConnectTimeoutMs = 3000;
constexpr int kRequestTimeoutMs = 5000;

class LocalizedUpdateError final : public std::exception {
public:
    explicit LocalizedUpdateError(std::wstring message)
        : m_message(std::move(message)) {}

    const std::wstring &Message() const noexcept { return m_message; }

    const char *what() const noexcept override {
        return "localized update check error";
    }

private:
    std::wstring m_message;
};

struct SemanticVersion {
    int major = 0;
    int minor = 0;
    int patch = 0;
};

struct HttpResponse {
    unsigned status = 0;
    std::string body;
};

std::optional<SemanticVersion> ParseSemanticVersion(std::wstring_view value) {
    if (value.empty()) {
        return std::nullopt;
    }

    std::size_t position = 0;
    if (value[position] == L'v' || value[position] == L'V') {
        ++position;
    }

    SemanticVersion result;
    int *parts[] = {&result.major, &result.minor, &result.patch};
    for (std::size_t part = 0; part < 3; ++part) {
        if (position >= value.size() || value[position] < L'0' || value[position] > L'9') {
            return std::nullopt;
        }

        int number = 0;
        while (position < value.size() && value[position] >= L'0' && value[position] <= L'9') {
            const int digit = value[position] - L'0';
            if (number > (std::numeric_limits<int>::max() - digit) / 10) {
                return std::nullopt;
            }
            number = number * 10 + digit;
            ++position;
        }
        *parts[part] = number;

        if (part < 2) {
            if (position >= value.size() || value[position] != L'.') {
                return std::nullopt;
            }
            ++position;
        }
    }

    if (position != value.size()) {
        return std::nullopt;
    }
    return result;
}

bool IsNewer(const SemanticVersion &candidate, const SemanticVersion &current) {
    if (candidate.major != current.major) return candidate.major > current.major;
    if (candidate.minor != current.minor) return candidate.minor > current.minor;
    return candidate.patch > current.patch;
}

std::wstring WithoutLeadingV(std::wstring value) {
    if (!value.empty() && (value.front() == L'v' || value.front() == L'V')) {
        value.erase(value.begin());
    }
    return value;
}

struct CloseInternetHandle {
    void operator()(HINTERNET handle) const noexcept { ::WinHttpCloseHandle(handle); }
};
using InternetHandle = std::unique_ptr<void, CloseInternetHandle>;

void CheckWinHttp(BOOL succeeded, const char *operation) {
    if (!succeeded) {
        throw std::system_error(static_cast<int>(::GetLastError()), std::system_category(), operation);
    }
}

HttpResponse DownloadLatestRelease() {
    const std::wstring user_agent = L"maccy-for-windows/" + std::wstring(AppConstants::kAppVersion);
    const InternetHandle session(::WinHttpOpen(user_agent.c_str(), WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    CheckWinHttp(session != nullptr, "WinHttpOpen");
    CheckWinHttp(::WinHttpSetTimeouts(session.get(), kConnectTimeoutMs, kConnectTimeoutMs,
        kRequestTimeoutMs, kRequestTimeoutMs), "WinHttpSetTimeouts");

    const InternetHandle connection(::WinHttpConnect(session.get(), kGitHubHost,
        INTERNET_DEFAULT_HTTPS_PORT, 0));
    CheckWinHttp(connection != nullptr, "WinHttpConnect");

    const InternetHandle request(::WinHttpOpenRequest(connection.get(), L"GET",
        kGitHubLatestReleaseTarget, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));
    CheckWinHttp(request != nullptr, "WinHttpOpenRequest");

    // WinHTTP validates the certificate and hostname using the Windows trust store.
    DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    CheckWinHttp(::WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY,
        &redirect_policy, sizeof(redirect_policy)), "WinHttpSetOption redirect policy");
    DWORD header_timeout = kRequestTimeoutMs;
    CheckWinHttp(::WinHttpSetOption(request.get(), WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT,
        &header_timeout, sizeof(header_timeout)), "WinHttpSetOption header timeout");

    constexpr wchar_t headers[] =
        L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
    CheckWinHttp(::WinHttpSendRequest(request.get(), headers, ARRAYSIZE(headers) - 1,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0), "WinHttpSendRequest");
    CheckWinHttp(::WinHttpReceiveResponse(request.get(), nullptr), "WinHttpReceiveResponse");

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    CheckWinHttp(::WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size, WINHTTP_NO_HEADER_INDEX), "WinHttpQueryHeaders");

    HttpResponse response{static_cast<unsigned>(status), {}};
    // The receive timeout only bounds an individual read. Also bound slow streams.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kRequestTimeoutMs);
    char buffer[8192];
    for (;;) {
        DWORD received = 0;
        CheckWinHttp(::WinHttpReadData(request.get(), buffer, sizeof(buffer), &received), "WinHttpReadData");
        if (std::chrono::steady_clock::now() >= deadline) {
            throw std::system_error(ERROR_WINHTTP_TIMEOUT, std::system_category(), "WinHttpReadData");
        }
        if (received == 0) {
            return response;
        }
        if (received > kMaximumResponseBytes - response.body.size()) {
            throw std::runtime_error("The update response exceeds the size limit");
        }
        response.body.append(buffer, received);
    }
}

std::optional<std::wstring> JsonString(const JsonObject &object, const winrt::hstring &key) {
    if (!object.HasKey(key)) {
        return std::nullopt;
    }
    const auto value = object.Lookup(key);
    if (!value || value.ValueType() != JsonValueType::String) {
        return std::nullopt;
    }
    return std::wstring(value.GetString());
}

JsonObject ParseLatestRelease(unsigned status, std::string_view body) {
    const auto text = Localization::TryFromUtf8(body);
    JsonValue document{nullptr};
    bool parsed = false;
    if (text) {
        // Release the factory before the update check's WinRT apartment shuts down.
        winrt::hresult_error activation_error;
        const auto factory = winrt::try_get_activation_factory<JsonValue, IJsonValueStatics>(activation_error);
        if (!factory) {
            throw activation_error;
        }
        parsed = factory.TryParse(winrt::hstring(*text), document);
    }
    JsonObject object{nullptr};
    if (parsed && document && document.ValueType() == JsonValueType::Object) {
        object = document.GetObject();
    }

    if (status != 200) {
        if (object) {
            const auto message = JsonString(object, L"message");
            if (message) {
                throw LocalizedUpdateError(Localization::Format(
                    IDS_UPDATE_HTTP_ERROR, {std::to_wstring(status), *message}));
            }
        }
        throw LocalizedUpdateError(Localization::Format(IDS_UPDATE_HTTP_STATUS, {std::to_wstring(status)}));
    }
    if (!parsed) {
        throw LocalizedUpdateError(Localization::Text(IDS_UPDATE_INVALID_JSON));
    }
    if (!object) {
        throw LocalizedUpdateError(Localization::Text(IDS_UPDATE_INVALID_RELEASE));
    }
    return object;
}

void ApplyUpdateResponse(UpdateCheckResult &result, unsigned status, std::string_view body) {
    Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    winrt::check_hresult(static_cast<HRESULT>(apartment));
    const auto release = ParseLatestRelease(status, body);
    const auto tag = JsonString(release, L"tag_name");
    if (!tag || tag->empty()) {
        throw LocalizedUpdateError(Localization::Text(IDS_UPDATE_RELEASE_TAG_MISSING));
    }
    result.latest_version = WithoutLeadingV(*tag);
    if (!ParseSemanticVersion(result.latest_version)) {
        throw LocalizedUpdateError(Localization::Text(IDS_UPDATE_RELEASE_VERSION_INVALID));
    }

    const auto url = JsonString(release, L"html_url");
    result.release_url = url && url->starts_with(kGitHubReleaseUrlPrefix) ? *url : kGitHubReleasePage;
    result.succeeded = true;
    result.update_available = IsNewerSemanticVersion(result.current_version, result.latest_version);
}

} // namespace

bool IsNewerSemanticVersion(std::wstring_view current, std::wstring_view candidate) {
    const auto current_version = ParseSemanticVersion(current);
    const auto candidate_version = ParseSemanticVersion(candidate);
    return current_version.has_value() && candidate_version.has_value() &&
        IsNewer(*candidate_version, *current_version);
}

UpdateChecker::~UpdateChecker() {
    Stop();
}

void UpdateChecker::SetWindow(HWND window) noexcept {
    std::lock_guard lock(m_mutex);
    m_window = window;
}

bool UpdateChecker::Start(UpdateCheckMode mode) {
    {
        std::lock_guard lock(m_mutex);
        if (m_stopping || m_checking) {
            return false;
        }
        // Reap a finished worker; never join while m_checking (L-05).
        if (m_worker.joinable()) {
            m_worker.join();
        }
        m_checking = true;
    }

    try {
        m_worker = std::thread(&UpdateChecker::Run, this, mode);
    } catch (...) {
        std::lock_guard lock(m_mutex);
        m_checking = false;
        return false;
    }
    return true;
}

bool UpdateChecker::IsChecking() const noexcept {
    std::lock_guard lock(m_mutex);
    return m_checking;
}

std::vector<UpdateCheckResult> UpdateChecker::TakeResults() {
    std::vector<UpdateCheckResult> results;
    std::lock_guard lock(m_mutex);
    results.swap(m_results);
    return results;
}

void UpdateChecker::Stop() noexcept {
    {
        std::lock_guard lock(m_mutex);
        m_stopping = true;
        m_window = nullptr;
    }
    if (m_worker.joinable()) {
        m_worker.join();
    }
    std::lock_guard lock(m_mutex);
    m_checking = false;
    m_results.clear();
}

void UpdateChecker::Run(UpdateCheckMode mode) {
    UpdateCheckResult result = Check(mode);
    HWND window = nullptr;
    {
        std::lock_guard lock(m_mutex);
        m_checking = false;
        if (!m_stopping) {
            m_results.push_back(std::move(result));
            window = m_window;
        }
    }
    if (window != nullptr) {
        ::PostMessageW(window, AppConstants::kUpdateCheckerResultMessage, 0, 0);
    }
}

namespace {

UpdateCheckResult CheckUpdate(UpdateCheckMode mode, std::optional<HttpResponse> response) {
    UpdateCheckResult result;
    result.mode = mode;
    result.current_version = AppConstants::kAppVersion;

    try {
        if (!ParseSemanticVersion(result.current_version)) {
            throw LocalizedUpdateError(Localization::Text(IDS_UPDATE_CURRENT_VERSION_INVALID));
        }
        if (!response) {
            response = DownloadLatestRelease();
        }
        ApplyUpdateResponse(result, response->status, response->body);
    } catch (const LocalizedUpdateError &error) {
        result.error = error.Message();
    } catch (const std::exception &error) {
        result.error = Localization::Format(
            IDS_UPDATE_NETWORK_ERROR, {Localization::FromUtf8(error.what())});
    } catch (const winrt::hresult_error &error) {
        result.error = Localization::Format(IDS_UPDATE_NETWORK_ERROR, {error.message()});
    } catch (...) {
        result.error = Localization::Text(IDS_UPDATE_UNKNOWN_ERROR);
    }
    return result;
}

} // namespace

UpdateCheckResult UpdateChecker::Check(UpdateCheckMode mode) {
    return CheckUpdate(mode, std::nullopt);
}

UpdateCheckResult EvaluateUpdateResponse(UpdateCheckMode mode, unsigned status, std::string_view body) {
    return CheckUpdate(mode, HttpResponse{status, std::string(body)});
}

# Changelog

## [1.5.1](https://github.com/halifox/maccy_for_windows/compare/v1.5.0...v1.5.1) (2026-12-25)


### Bug Fixes

* **ui:** select installed fonts by locale and consolidate third-party notices ([8834d12](https://github.com/halifox/maccy_for_windows/commit/8834d12f0b7313fc0e1a85d479af358af9d15c6a))

## [1.5.0](https://github.com/halifox/maccy_for_windows/compare/v1.4.5...v1.5.0) (2026-12-25)


### Features

* **settings:** make preferences resizable and adapt layouts to DPI and available space ([44ede4e](https://github.com/halifox/maccy_for_windows/commit/44ede4efe33d1f8562951a7a2ffae46324a7c24c))

## [1.4.5](https://github.com/halifox/maccy_for_windows/compare/v1.4.4...v1.4.5) (2026-12-25)


### Bug Fixes

* restore short Unicode matches and speed up history searches ([f613d77](https://github.com/halifox/maccy_for_windows/commit/f613d7763a86dcad74d98c52c840b8d79fe259b2))


### Performance Improvements

* keep clipboard and tray services active before creating the history dialog ([bacb1a7](https://github.com/halifox/maccy_for_windows/commit/bacb1a704708132b569744807a3e88d4f40a0e1e))
* skip impossible metadata matches in exact history searches ([7f4d848](https://github.com/halifox/maccy_for_windows/commit/7f4d84878623e1ce4dabc942f4d23c497e33dbc1))
* streamline exact searches, worker notifications and history updates ([4324e3f](https://github.com/halifox/maccy_for_windows/commit/4324e3fffe1da233c399266a6b4de90d5eedb1b7))

## [1.4.4](https://github.com/halifox/maccy_for_windows/compare/v1.4.3...v1.4.4) (2026-12-25)


### Bug Fixes

* include a verified SHA-256 checksum with Windows installers ([7cfa7b5](https://github.com/halifox/maccy_for_windows/commit/7cfa7b547416b5b7deaba96ac33ae5933771a297))
* reduce history memory usage and publish installer checksums ([398cd75](https://github.com/halifox/maccy_for_windows/commit/398cd755516e897e7b0cba43def36a0895f7a7c7))


### Performance Improvements

* reduce resident history memory and avoid sorting image blobs ([59c102b](https://github.com/halifox/maccy_for_windows/commit/59c102bbb3bdbcde00d548194941ea57016ee884))

## [1.4.3](https://github.com/halifox/maccy_for_windows/compare/v1.4.2...v1.4.3) (2026-12-25)


### Performance Improvements

* update history incrementally and load thumbnails on demand ([a63f176](https://github.com/halifox/maccy_for_windows/commit/a63f17624068ec70d0c8ba7181d403472e08374e))

## [1.4.2](https://github.com/halifox/maccy_for_windows/compare/v1.4.1...v1.4.2) (2026-11-04)


### Bug Fixes

* audit findings, popup, history scroll, and preview shortcut ([597d40f](https://github.com/halifox/maccy_for_windows/commit/597d40f7e4a6d031f9bb1bae5acebc84a8f70c48))
* **build:** resolve VS18 compile errors for RC and COM headers ([924edd1](https://github.com/halifox/maccy_for_windows/commit/924edd1f0237efaa3f40a1cbf0c781bbe6902805))
* **clipboard:** capture ignore and top-down bitmap (P4) ([a2b3f23](https://github.com/halifox/maccy_for_windows/commit/a2b3f2378733b9343d6e87a02455ae1180d4e246))
* **clipboard:** close remaining deferred low-audit items ([87866b5](https://github.com/halifox/maccy_for_windows/commit/87866b5e709eb0d1cb56a0a8df522cb382f1edc4))
* **clipboard:** suppress self-write echoes by sequence (H-01, H-02, H-03, H-08) ([e12c74f](https://github.com/halifox/maccy_for_windows/commit/e12c74f04239f946b09e6f56b909a916a7cc8bd6))
* **history:** keep list scrolling from stalling the cursor ([02bd980](https://github.com/halifox/maccy_for_windows/commit/02bd9800d5050a942d46d36342e00457b1ce5e0c))
* **history:** scroll the wheel like a normal list ([57259cf](https://github.com/halifox/maccy_for_windows/commit/57259cff66c65edb139d1b700065ac3b2d0ddbc7))
* **hotkey:** harden hook, preview, thumbnail, and settings save (P6) ([bc2de3d](https://github.com/halifox/maccy_for_windows/commit/bc2de3d5a5b659ea8ca35feb96b7e5a6ccf78bcc))
* **hotkey:** match digit pin shortcuts from the numpad (L-16/L-21) ([7672c45](https://github.com/halifox/maccy_for_windows/commit/7672c454fa6357b7553c41e1fd2497019ad012ae))
* **hotkey:** toggle the Win chord when the key goes down ([68d7f7b](https://github.com/halifox/maccy_for_windows/commit/68d7f7ba4c5b97cd3297ce0447d377bf24ca7847))
* **paste:** harden focus restore, SendInput, and paste gating (P2) ([20d150d](https://github.com/halifox/maccy_for_windows/commit/20d150de799070bdb31707538b172ac8ff09da41))
* **popup:** dismiss on click-outside and focus-based toggle ([4e79327](https://github.com/halifox/maccy_for_windows/commit/4e793272ea16e3cd0eef30e58f908312b48b35f3))
* **popup:** restore the window that was in front when closing ([47dd3e3](https://github.com/halifox/maccy_for_windows/commit/47dd3e3f4f3128c42d1be51949abb871806d6f1b))
* **popup:** toggle by visibility and dismiss only on outside click ([03c9f71](https://github.com/halifox/maccy_for_windows/commit/03c9f713267e3b61dfd52d2d0260b6e499395798))
* **preview:** keep Ctrl+Space from typing or clicking buttons ([c80cc0f](https://github.com/halifox/maccy_for_windows/commit/c80cc0fc6f3fe8b6cf671eade2c0a03480a6292a))
* **preview:** run PreviewWindow on the UI thread (C-02) ([f540a8e](https://github.com/halifox/maccy_for_windows/commit/f540a8ece1933a1a7fb13133e77f7b55a7f6e689))
* **preview:** stop preview worker before owner destroy (C-01, M-17) ([42f295e](https://github.com/halifox/maccy_for_windows/commit/42f295ed6107e0e756544b3fd721d0b1841c57ee))
* **settings:** unify ignore policy and fix loadingList stuck (P3) ([0ba494e](https://github.com/halifox/maccy_for_windows/commit/0ba494eac9fdd062dc4798ebd1dfda19988e7a51))
* **tray:** handle NOTIFYICON_VERSION_4 callback packing (L-13) ([7ece806](https://github.com/halifox/maccy_for_windows/commit/7ece806fdd0464f8103381ef86d29e05fe95b5a9))
* **ui:** address remaining low audit debt (P7) ([206da19](https://github.com/halifox/maccy_for_windows/commit/206da19780d2837170ca4dad6ee8abf905f72cdb))
* **ui:** ignore async callbacks after shutdown (H-05) ([54897b6](https://github.com/halifox/maccy_for_windows/commit/54897b629d8d7823b351c826fb1acdad5d7c7f08))


### Performance Improvements

* **storage:** async hot writes and bound regex search (P5) ([5203881](https://github.com/halifox/maccy_for_windows/commit/5203881a6619a864565b7494c55a8c850d0d701d))

## [1.4.1](https://github.com/halifox/maccy_for_windows/compare/v1.4.0...v1.4.1) (2026-11-03)


### Bug Fixes

* **popup:** prevent flash-close on hotkey open ([80b4bd5](https://github.com/halifox/maccy_for_windows/commit/80b4bd5efaddd0b004e57127aa15d8ba12f647e2))
* **popup:** prevent flash-close on hotkey open ([28432d7](https://github.com/halifox/maccy_for_windows/commit/28432d70c473689bac216b5496c3eff1489c3440))

## [1.4.0](https://github.com/halifox/maccy_for_windows/compare/v1.3.3...v1.4.0) (2026-10-15)


### Features

* localize WTL UI and migrate update checker dependencies ([4311694](https://github.com/halifox/maccy_for_windows/commit/4311694567f7f7616af9ba5e1e226e3fec3e4524))

## [1.3.3](https://github.com/halifox/maccy_for_windows/compare/v1.3.2...v1.3.3) (2026-10-14)


### Bug Fixes

* reset history highlight when reopening popup ([8e7a52e](https://github.com/halifox/maccy_for_windows/commit/8e7a52e054ab5ff05e2b865bb3597f3d4a7915f5))
* reset history highlight when reopening popup ([ae4bc9a](https://github.com/halifox/maccy_for_windows/commit/ae4bc9a293e1a8c8f8148f6bdd4c647727046847))

## [1.3.2](https://github.com/halifox/maccy_for_windows/compare/v1.3.1...v1.3.2) (2026-10-09)


### Bug Fixes

* **history:** reset list scroll position when opening ([ef0045b](https://github.com/halifox/maccy_for_windows/commit/ef0045ba8106c09c1b6e4a316d44af1ed71ea5b4))
* **history:** reset list scroll position when opening ([e98a774](https://github.com/halifox/maccy_for_windows/commit/e98a77417dd34f25d29fb08e7db70d1271f3f0b6))

## [1.3.1](https://github.com/halifox/maccy_for_windows/compare/v1.3.0...v1.3.1) (2026-10-08)


### Bug Fixes

* **installer:** avoid force terminating maccy ([94acb80](https://github.com/halifox/maccy_for_windows/commit/94acb8053c3663d863c02722dbeb9bd0a43bac61))
* **installer:** avoid force terminating maccy ([ddae890](https://github.com/halifox/maccy_for_windows/commit/ddae8909275cb160ab814cbfe5b72ced47844976))
* validate and clear settings hotkeys ([b57867d](https://github.com/halifox/maccy_for_windows/commit/b57867dd77aaf05a82a831a067a100369ade6843))
* validate and clear settings hotkeys ([dc3b5c3](https://github.com/halifox/maccy_for_windows/commit/dc3b5c364e43691c7ca8808f70326d006b503a11))

## [1.3.0](https://github.com/halifox/maccy_for_windows/compare/v1.2.2...v1.3.0) (2026-09-30)


### Features

* add asynchronous history image thumbnails ([6204583](https://github.com/halifox/maccy_for_windows/commit/6204583abe00e41c33609f2dd58df4f6c9c7071b))
* add history image thumbnail rendering\n\nCo-Authored-By: Claude Opus 5.5 &lt;noreply@anthropic.com&gt; ([847e587](https://github.com/halifox/maccy_for_windows/commit/847e587983f6a3c4694a41f652c5960c8e88a244))
* decode history thumbnails asynchronously ([42d3d02](https://github.com/halifox/maccy_for_windows/commit/42d3d02a042383e9db48e16467e69668b782d980))
* load history image thumbnails asynchronously\n\nCo-Authored-By: Claude Opus 5.5 &lt;noreply@anthropic.com&gt; ([a0139f9](https://github.com/halifox/maccy_for_windows/commit/a0139f9ec76b1cb02e726d795298cf5e3dd79cb1))


### Bug Fixes

* hide image placeholder text ([7944f0d](https://github.com/halifox/maccy_for_windows/commit/7944f0d13bef705d79ba17b5c579f83baaaf048d))
* prevent menu shortcut clipping ([41d326a](https://github.com/halifox/maccy_for_windows/commit/41d326a7d38f1df470fef848950e366e9a206443))
* prevent menu shortcut clipping ([ace0ec5](https://github.com/halifox/maccy_for_windows/commit/ace0ec5e5a1f1ead8a72cd6259a554d123be1620))
* **preview:** avoid full decoding of large text ([f383275](https://github.com/halifox/maccy_for_windows/commit/f38327559fa7e9ea7933c2d7b78551113a963bea))
* **preview:** bound large text decoding ([57ecf79](https://github.com/halifox/maccy_for_windows/commit/57ecf798a59d86ace1d2da3a3440f0c2798a43ef))

## [1.2.2](https://github.com/halifox/maccy_for_windows/compare/v1.2.1...v1.2.2) (2026-09-29)


### Bug Fixes

* **settings:** initialize ignore lists before populating ([2e9527b](https://github.com/halifox/maccy_for_windows/commit/2e9527b983fcbdbdcb96bf7093189cdabcf96f9c))
* **settings:** show clipboard ignore entries on first visit ([1f18fa8](https://github.com/halifox/maccy_for_windows/commit/1f18fa87149c63a4caf8d146f487ee1de54d469f))
* **ui:** center and scale preview button icon ([cd82c7b](https://github.com/halifox/maccy_for_windows/commit/cd82c7b8c5c76095f59998a6eeb890ce7c519965))
* **ui:** center preview button icon ([305d011](https://github.com/halifox/maccy_for_windows/commit/305d011fcdf29d040b0856b3db3343d153136614))

## [1.2.1](https://github.com/halifox/maccy_for_windows/compare/v1.2.0...v1.2.1) (2026-09-29)


### Bug Fixes

* **settings:** keep main tab font consistent with page text ([3c13b37](https://github.com/halifox/maccy_for_windows/commit/3c13b37a106c6907047e42145c3bccdc67e83f90))
* **settings:** repair DPI-aware layout for settings pages ([3473bf4](https://github.com/halifox/maccy_for_windows/commit/3473bf4db2956935ae8a45b68adfced56d7d05ae))
* **settings:** widen text controls for scaled displays ([59653b6](https://github.com/halifox/maccy_for_windows/commit/59653b6c2c17687d7a0833a14312be78d120ab8c))
* **ui:** align history and footer heights for dpi ([59ff7c8](https://github.com/halifox/maccy_for_windows/commit/59ff7c8b06eefc4d34f3dec836271cf934e395d3))
* **ui:** make window layouts DPI-aware ([f486fe7](https://github.com/halifox/maccy_for_windows/commit/f486fe7504b699292fb1baddc016cffb9c2ab023))
* **window:** make history popup DPI-aware ([710da38](https://github.com/halifox/maccy_for_windows/commit/710da382176a99bf1121689c5ad7a83dc6781700))
* **window:** preserve logical popup size across DPI changes ([bdd6aeb](https://github.com/halifox/maccy_for_windows/commit/bdd6aeb2ea7c812c5ab9628eb16d2a669ab7b8a5))
* **window:** rely on dialog template for preview DPI layout ([35b9fe8](https://github.com/halifox/maccy_for_windows/commit/35b9fe8e6d81c89b2c6b618b8c93bb484537150c))

## [1.2.0](https://github.com/halifox/maccy_for_windows/compare/v1.1.0...v1.2.0) (2026-09-28)


### Features

* **hotkey:** add low-level shortcut capture ([20d7f4e](https://github.com/halifox/maccy_for_windows/commit/20d7f4ef02558c55a3781cb6e5219af6e908fce1))
* **hotkey:** add low-level shortcut capture ([de2dae3](https://github.com/halifox/maccy_for_windows/commit/de2dae30c84543629fcaf3f6592d8e5900e22e0b))
* **hotkey:** intercept Win+V to open popup ([af65801](https://github.com/halifox/maccy_for_windows/commit/af658018be4ab4b71a4d108167be5d96f3f06192))

## [1.1.0](https://github.com/halifox/maccy_for_windows/compare/v1.0.5...v1.1.0) (2026-09-25)


### Features

* add tag-driven versioning and update checks ([83e718e](https://github.com/halifox/maccy_for_windows/commit/83e718e271994e4be2ff66afb767ce9bc213a243))
* added application icon to settings window ([b019631](https://github.com/halifox/maccy_for_windows/commit/b019631a342565730e4a3591d487b48db472a5c0))
* added clipboard history management and settings UI ([820e257](https://github.com/halifox/maccy_for_windows/commit/820e257b04cf3c3ba240758ca6762662e01a8d69))
* added clipboard history tracking and UI components ([2da3caf](https://github.com/halifox/maccy_for_windows/commit/2da3caff32c2a7d088d0925ae21829d02ebb8ff7))
* added clipboard monitoring and history management ([df17b37](https://github.com/halifox/maccy_for_windows/commit/df17b37c2db4dff3e5ff52c8a5eac0c9a21d45d7))
* added clipboard payload storage ([3161758](https://github.com/halifox/maccy_for_windows/commit/3161758d35786702c978618eaafcd4c2713ad73d))
* added clipboard preview and enhance UI controls ([ea0e424](https://github.com/halifox/maccy_for_windows/commit/ea0e424316d609b11f0a995631c09f484e52b2c5))
* added clipboard preview window ([1620a91](https://github.com/halifox/maccy_for_windows/commit/1620a916a4034dd3c6edcd1f882919d106dddf59))
* added clipboard rules and storage system ([a1a7947](https://github.com/halifox/maccy_for_windows/commit/a1a7947a98f04b43c50bd7a4423f349d0232fd7f))
* added combo box layout control ([46f2acb](https://github.com/halifox/maccy_for_windows/commit/46f2acbc44b810d904cc71b839ae1ac9a2dc60d0))
* added DPI scaling support and preview window height adjustment ([33da53d](https://github.com/halifox/maccy_for_windows/commit/33da53dee7602c49c91582bf1de06dbf523eb2cb))
* added footer button redraw logic ([afd2daf](https://github.com/halifox/maccy_for_windows/commit/afd2daf8d45dcfebbf51d8aeb073a96a04d4d262))
* added hex color swatch support ([329a9ba](https://github.com/halifox/maccy_for_windows/commit/329a9ba1bff5d8bef5a5b809d766c05ff6831182))
* added history generation invalidation on edit change ([a4b131b](https://github.com/halifox/maccy_for_windows/commit/a4b131b3f410aedbcae431c65eb5941e279e7039))
* added ignore pages functionality ([7cdd40e](https://github.com/halifox/maccy_for_windows/commit/7cdd40ec765b4ba5694e3f48aaa78dc190f1b2b0))
* added method to force redraw of history lists ([0a05ed9](https://github.com/halifox/maccy_for_windows/commit/0a05ed9d7ad059240ecc392e37746aeb4e373693))
* added NSIS installer configuration and documentation ([f6a1d4c](https://github.com/halifox/maccy_for_windows/commit/f6a1d4c459e36a6c32ef0ba73459f08cd2576076))
* added option to enforce bundling of MSVC runtime ([8842b18](https://github.com/halifox/maccy_for_windows/commit/8842b183d727f5cb8a4fe073e7ca42e5c935d4e1))
* added popup activation message handling ([8a5c2ac](https://github.com/halifox/maccy_for_windows/commit/8a5c2ac5ac6f9b1fef7c9737ff06bc2eaf23f9ae))
* added popup position tracking ([2bdf623](https://github.com/halifox/maccy_for_windows/commit/2bdf6234de37470bbcaddea9bb343558fcc78e9a))
* added preview window layout and navigation enhancements ([770b758](https://github.com/halifox/maccy_for_windows/commit/770b758a42d5e4cd2d68075e274f0cb6266ff4f6))
* added project-specific ignore patterns ([4094a84](https://github.com/halifox/maccy_for_windows/commit/4094a8413f74a5c0672dc607656d935a5b0c10dc))
* added search clear and preview buttons to UI ([f4d205c](https://github.com/halifox/maccy_for_windows/commit/f4d205c9ec72ffe3057cae207b5b320e0d215796))
* added search clear functionality and improve UI interactions ([6fe8795](https://github.com/halifox/maccy_for_windows/commit/6fe8795e5c28db91ba34273ba562161b03959d04))
* added search cue text to clipboard history input ([039f244](https://github.com/halifox/maccy_for_windows/commit/039f2448e3ecb0b44915a74991b68fc0e894daa0))
* added search header layout functionality ([dce3338](https://github.com/halifox/maccy_for_windows/commit/dce3338869680d29f5ff1aefcf0ea9088e80d2e7))
* added setting to respect windows clipboard history markers ([bf20082](https://github.com/halifox/maccy_for_windows/commit/bf20082621e4519030c8436d8247930bea51e391))
* added shellapi.h include ([8af2e28](https://github.com/halifox/maccy_for_windows/commit/8af2e2860a71a6bdc1716de4623519f8e8f3d3f1))
* added system rounded corners support ([1aa982d](https://github.com/halifox/maccy_for_windows/commit/1aa982d6009d33854e2282b65d888227d416dcdd))
* added tray icon support ([1a1983a](https://github.com/halifox/maccy_for_windows/commit/1a1983a00a6b63acdffb164817ba420d84399981))
* added update check settings and check button ([d963ae5](https://github.com/halifox/maccy_for_windows/commit/d963ae5a21d6b51cd5c9644f48d7af3ec95814dc))
* added window size controls and UI enhancements ([2fe9760](https://github.com/halifox/maccy_for_windows/commit/2fe976001f288313b6a3e6d6ac2bea4d4176f5ec))
* adjusted history control layout and sizing ([5ce054a](https://github.com/halifox/maccy_for_windows/commit/5ce054a3d24de0d01247b91b305767aa8f33835d))
* adjusted paste behavior logic and constants ([0fa8b39](https://github.com/halifox/maccy_for_windows/commit/0fa8b3970e5151d58946b97f59264217be2ad850))
* adjusted popup window dimensions and layout ([9538f98](https://github.com/halifox/maccy_for_windows/commit/9538f9860d32b3110ce1ed74c9394d01a52359c4))
* adjusted settings UI layout and dimensions ([5d477ff](https://github.com/halifox/maccy_for_windows/commit/5d477ff8631656cfbaafed4ae603f599d7e6ea8c))
* **database:** added copy tracking and enhance history management ([ca6704e](https://github.com/halifox/maccy_for_windows/commit/ca6704e2914bc6849a1c18a9381a72333baaf3f8))
* enhanced clipboard history preview functionality ([78ddd41](https://github.com/halifox/maccy_for_windows/commit/78ddd41b32bfe2aef57a0dc7e5c60afc8fa40349))
* enhanced clipboard paste behavior ([e928b19](https://github.com/halifox/maccy_for_windows/commit/e928b19440922a597d70b54a3a0822a5b5619f79))
* enhanced history interaction and preview functionality ([d56b701](https://github.com/halifox/maccy_for_windows/commit/d56b70126df0f8e1abaf66184cc81fc4c9c73094))
* enhanced keyboard navigation and footer interaction ([6adddba](https://github.com/halifox/maccy_for_windows/commit/6adddbaa830cd491aa11124bd4d7833c52bff5e8))
* enhanced popup positioning flexibility ([699cf61](https://github.com/halifox/maccy_for_windows/commit/699cf61a59ee5469c33c182463250bfe3a23708b))
* enhanced window positioning logic ([7716e5e](https://github.com/halifox/maccy_for_windows/commit/7716e5ed9f9ee84ac117d76deb21f3edd7ad3ea5))
* improved clipboard history item layout and rendering ([75f2de7](https://github.com/halifox/maccy_for_windows/commit/75f2de7ee94f5e79004ff08ff0c771dad4e33672))
* improved popup positioning logic ([32b33bb](https://github.com/halifox/maccy_for_windows/commit/32b33bb13c1856319f87315861deb7a624a4bb71))
* **installer:** per-user install, in-place upgrades, and optional data cleanup ([250970d](https://github.com/halifox/maccy_for_windows/commit/250970d4eab5410cb8e0b9d743aae9bf2436d7e5))
* introduced centralized constants and platform configuration ([3b5d4f6](https://github.com/halifox/maccy_for_windows/commit/3b5d4f6da442e9ee4abf0000cc65a8e1b5951b78))
* introduced single instance management with mutex and activation window ([351072e](https://github.com/halifox/maccy_for_windows/commit/351072e41aad7fcbf2b17aa55e7640a8091c6c36))
* refactored clipboard data storage and search ([7f08344](https://github.com/halifox/maccy_for_windows/commit/7f0834464da19cae959a1dd3d0f5adf71c664028))
* refactored UI layout and add scrollable pages ([554fda7](https://github.com/halifox/maccy_for_windows/commit/554fda7eff0f3a2c6eed604725be291f35bbf142))
* removed obsolete backup file ([73d405d](https://github.com/halifox/maccy_for_windows/commit/73d405df8a2a2b9f37227173ed6575d085b27297))
* **settings:** added edit functionality for pins and ignore items ([382e71a](https://github.com/halifox/maccy_for_windows/commit/382e71ab521e46f73a36da1df9abea64eac3c188))
* **settings:** added pin key management and settings UI ([8321dac](https://github.com/halifox/maccy_for_windows/commit/8321dac7386768d66e3e69b8002912da01ef7d77))
* **third_party/sqlite:** added SQLite 3.53.4 as a static library ([ef000e3](https://github.com/halifox/maccy_for_windows/commit/ef000e391ed080c1bc8b7b7dce243030c17fcb48))
* **third_party:** added WTL 10.01 release with samples and templates ([e78d69a](https://github.com/halifox/maccy_for_windows/commit/e78d69a22d03919d3d48ecc93807e9c76eb5332c))
* **third_party:** removed WTL 10.01 samples and app wizard ([fed5a64](https://github.com/halifox/maccy_for_windows/commit/fed5a64c0e6e5a54591e7557d512012d4851fe3a))
* updated behavior hint logic and text ([76b8047](https://github.com/halifox/maccy_for_windows/commit/76b8047dab8e13f133641769318039151657176d))
* updated clipboard history UI and rendering logic ([567e073](https://github.com/halifox/maccy_for_windows/commit/567e0736ce702421e9f90a4cd94b974da59570d4))
* updated popup positioning behavior ([7a5cded](https://github.com/halifox/maccy_for_windows/commit/7a5cded6699210fbd64aced8a3011e7f98d9752d))
* updated settings UI and behavior ([8d9ec18](https://github.com/halifox/maccy_for_windows/commit/8d9ec18322d8cc6749938287736424aab5e7bd2b))
* updated settings UI layout and positioning ([4c6472e](https://github.com/halifox/maccy_for_windows/commit/4c6472e66407fcc39c6295c1b31ce8196cdc1e01))
* updated UI layout and controls ([9bb34c2](https://github.com/halifox/maccy_for_windows/commit/9bb34c2939ece825ab19ee67e5db6dae49a0980e))


### Bug Fixes

* adjusted control dimensions in settings dialog ([2645005](https://github.com/halifox/maccy_for_windows/commit/2645005bf68aa0da7d16629a07b187b66aaff1a4))
* adjusted control dimensions in settings dialog ([209e523](https://github.com/halifox/maccy_for_windows/commit/209e523d64cc910cda20feb719d921ca37a61515))
* adjusted default window dimensions ([ea8c9c7](https://github.com/halifox/maccy_for_windows/commit/ea8c9c70fb1029685a774c6e808349a559ab167f))
* adjusted layout and positioning in settings UI ([50914aa](https://github.com/halifox/maccy_for_windows/commit/50914aa9a0542e64d18e6b790d23c393fc789245))
* adjusted layout positions in settings dialog ([f0e13e9](https://github.com/halifox/maccy_for_windows/commit/f0e13e9b288e4c527eb15b4c18d57a214ed14c74))
* adjusted layout positions in settings dialog ([68a4cdd](https://github.com/halifox/maccy_for_windows/commit/68a4cdd442cefe431dbf651b377a5193274fd33e))
* adjusted preview window visibility logic ([09f835f](https://github.com/halifox/maccy_for_windows/commit/09f835ff5ae5b77eb92f7628b9446b5baf8e73d1))
* adjusted UI layout and font sizing ([433e668](https://github.com/halifox/maccy_for_windows/commit/433e668a7b4bf14e26ebfdfd4600f23634e18de6))
* adjusted window positioning margin ([d217189](https://github.com/halifox/maccy_for_windows/commit/d217189ae0162cd580892c6f6e8a4ade4d267b02))
* **ci:** use Visual Studio 2026 CMake generator ([a739dd5](https://github.com/halifox/maccy_for_windows/commit/a739dd592063d25d97bbd6cb7f87bde9bb2b017e))
* handled clipboard operations with error recovery ([237ce80](https://github.com/halifox/maccy_for_windows/commit/237ce80f5e3f28aa1fbecdd00ca3c93fd9749c40))
* hid main window before opening settings ([ae89f8a](https://github.com/halifox/maccy_for_windows/commit/ae89f8ade9d887850cecc605198880db06cff4e7))
* **release-test:** exercise patch release ([5c457d9](https://github.com/halifox/maccy_for_windows/commit/5c457d9dd2529826747e31c4e33d9944291b67b9))
* **release-test:** exercise patch release ([eb391eb](https://github.com/halifox/maccy_for_windows/commit/eb391ebb4eb305e3aff56e5641ff0477af22530b))
* **release-test:** exercise patch release ([bc276e2](https://github.com/halifox/maccy_for_windows/commit/bc276e2c3ff713689b03e352f482f20566ebf427))
* **release-test:** exercise patch release ([704a75f](https://github.com/halifox/maccy_for_windows/commit/704a75f3ac6003830a9905345f10dd10ef8ba8ee))
* removed hardcoded window title ([315a866](https://github.com/halifox/maccy_for_windows/commit/315a866c6b800378906537fe55efccc8dae30d74))
* removed unused and deprecated UI elements ([efe7715](https://github.com/halifox/maccy_for_windows/commit/efe7715caf6279f0aca389b2f0817d2528233a03))
* terminate Maccy before uninstall ([dc0aecf](https://github.com/halifox/maccy_for_windows/commit/dc0aecf7952139fe8f704828fb2a6ec983d3d4c6))
* updated clipboard test to handle clipboard opening ([adca356](https://github.com/halifox/maccy_for_windows/commit/adca356135a13a2f79c0d4ce65c8aee4058e6224))
* updated control layout ([c0955e2](https://github.com/halifox/maccy_for_windows/commit/c0955e2ee6f9185405609d44bb58ece17ee84157))
* updated control position and size ([6d38dda](https://github.com/halifox/maccy_for_windows/commit/6d38dda512d1dfef6cc8fb99a13e127f02a74392))
* updated documentation and remove unused file reference ([8f2a075](https://github.com/halifox/maccy_for_windows/commit/8f2a075c5cccf68ab3dd0d4089fd6d8499829729))
* updated hotkey configuration ([50a9d18](https://github.com/halifox/maccy_for_windows/commit/50a9d18ea9b1ee9c9eda15194258c207bf945a2f))
* updated ignored clipboard types ([bd34044](https://github.com/halifox/maccy_for_windows/commit/bd340447f3683c2d2f7bf97250aa907d6f7b1d9b))
* updated layout and sizing in settings UI ([7124e9d](https://github.com/halifox/maccy_for_windows/commit/7124e9de358eb32c6d1adf9d9c7ec0ecddf84b1f))
* updated settings handling in window ([a06a404](https://github.com/halifox/maccy_for_windows/commit/a06a40487d5d4b0021a704c656767608b5378b51))
* updated tray menu text labels ([923e757](https://github.com/halifox/maccy_for_windows/commit/923e757ed10d88d57d6b265dd9fcf58562653d3a))
* updated UI layout and controls ([89c5ff0](https://github.com/halifox/maccy_for_windows/commit/89c5ff021efb4172ec91c98f33f3da1c08463db7))
* updated User-Agent string in UpdateChecker ([1053753](https://github.com/halifox/maccy_for_windows/commit/10537530139a8b3c7c27a2ce6dcb0c1ad92c240e))
* 防止应用重复启动多个实例 ([d80e6bb](https://github.com/halifox/maccy_for_windows/commit/d80e6bbec368fa15b31a937692cbc92c5391589b))


### Performance Improvements

* improved UI responsiveness ([b1305eb](https://github.com/halifox/maccy_for_windows/commit/b1305eb455d30e25a64922db9e69587bfae51c6a))

## [1.0.5](https://github.com/halifox/maccy_for_windows/compare/v1.0.4...v1.0.5) (2026-09-25)


### Bug Fixes

* **release-test:** exercise patch release ([5c457d9](https://github.com/halifox/maccy_for_windows/commit/5c457d9dd2529826747e31c4e33d9944291b67b9))
* **release-test:** exercise patch release ([eb391eb](https://github.com/halifox/maccy_for_windows/commit/eb391ebb4eb305e3aff56e5641ff0477af22530b))

## [1.0.4](https://github.com/halifox/maccy_for_windows/compare/v1.0.3...v1.0.4) (2026-09-25)


### Bug Fixes

* **release-test:** exercise patch release ([bc276e2](https://github.com/halifox/maccy_for_windows/commit/bc276e2c3ff713689b03e352f482f20566ebf427))
* **release-test:** exercise patch release ([704a75f](https://github.com/halifox/maccy_for_windows/commit/704a75f3ac6003830a9905345f10dd10ef8ba8ee))

## 变更记录

## Unreleased

### Breaking Changes

- Removed direct clipboard monitor usage from main window, replaced with application controller
- Removed direct update checker usage from main window, replaced with application controller

### Added

- Added application controller to manage clipboard and preview operations, with improved event handling and reduced direct dependencies
- Added experimental tray icon management with improved icon loading and updating, now supports dynamic theme changes
- Added visual indicator for search clear button in history view, with improved interaction and feedback

### Changed

- Updated clipboard handling to use new application controller architecture
- Improved tray icon management with new class-based implementation
- Refactored clipboard monitoring with safer global memory handling
- Added support for Ctrl+U shortcut to clear search input with improved keyboard navigation and focus handling, now works with new application controller architecture
- Improved search clear button interaction with mouse and keyboard with visual feedback
- Updated MSVC runtime detection to sort by version numerically with improved compatibility checks and fallback logic

### Fixed

- Fixed clipboard write operation to use new application controller architecture
- Fixed clipboard clear operation to use new application controller architecture
- Added check to ensure MSVC runtime is not older than the toolset version

### Security

- Added secure handling of global memory buffers in clipboard operations
- Added option to fail if MSVC runtime DLLs cannot be bundled

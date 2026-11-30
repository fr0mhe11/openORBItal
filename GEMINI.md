# GEMINI.md — `openORBItal` (Qt 6 + Kirigami)

## Project Overview
`openORBItal` is a native **C++20 + Qt 6 + Kirigami (QML)** cross-platform manager for viewing, backing up (JSON/CSV), and safely deleting your own `orbi.kr` posts on both **Linux Desktop** and **Android**.

It was ported from the Python + PySide6 (Qt Widgets) reference implementation in `../openORBItal-0.3.0/` so that a single codebase can target KDE/Linux (preserving native system theming) and Android APK builds with **zero third-party C/C++ networking or HTML-parsing dependencies**.

UI language is **Korean only**.

---

## Architecture & Directory Map

```text
openorbital-kirigami/
├── CMakeLists.txt                  # C++20, Qt 6 + KF6Kirigami, desktop & Android targets
├── resources/
│   ├── logo.png
│   └── icons/*-symbolic.svg        # 13 bundled rounded mobile symbolic SVGs (ColorScheme-Text)
├── src/
│   ├── main.cpp                    # GUI entry point + `--cli` dispatch
│   ├── cli/CliRunner.{h,cpp}       # Headless `--cli` scraper smoke test
│   ├── core/
│   │   ├── Config.h                # Conservative pacing, rate-limit, and safety constants
│   │   ├── Models.h                # Post, ActionStatus, AppMode, ActionResult, BatchSummary
│   │   ├── Selectors.{h,cpp}       # URL/ID normalization, GTM + HTML uid fallback, Retry-After, lock ID parsing
│   │   ├── Pacer.{h,cpp}           # Non-blocking AIMD / fixed rate-based pacer (QElapsedTimer)
│   │   ├── Cooldown.{h,cpp}        # Interruptible 1-second tick countdown (QTimer)
│   │   ├── OrbiClient.{h,cpp}      # In-memory QNetworkAccessManager + QNetworkCookieJar, login & verify
│   │   ├── TimelineFetcher.{h,cpp} # Async cursor-paginated JSON timeline walker (excludes locked from cap in delete mode)
│   │   ├── BatchDeleter.{h,cpp}    # Async sequential deleter with ManualRedirectPolicy & hard lock guard
│   │   └── Exporter.{h,cpp}        # UTF-8 JSON + UTF-8 BOM RFC 4180 CSV exporter
│   ├── app/
│   │   ├── PostListModel.{h,cpp}   # QAbstractListModel with MAX_BATCH=300 cap, delete lock blocking, status tracking
│   │   ├── LockListModel.{h,cpp}   # Virtualized, filterable model for unlimited locked post IDs
│   │   ├── LogModel.{h,cpp}        # Timestamped activity log capped at 5000 lines
│   │   └── AppController.{h,cpp}   # QML-facing controller, in-memory lock list & explicit file import/export
│   ├── platform/
│   │   ├── PlatformHelper.{h,cpp}  # Android JNI keep-alive/WebView login bridge & desktop WebLoginDialog launcher
│   │   └── WebLoginDialog.{h,cpp}  # Off-the-record Qt6WebEngineWidgets social/web login dialog (desktop only)
│   └── qml/
│       ├── Main.qml                # Kirigami.ApplicationWindow, GlobalDrawer sidebar, mobile NavigationTabBar
│       ├── LoginPage.qml           # Mobile-card login page
│       ├── PostsPage.qml           # Adaptive desktop table / mobile 3-line card list (with URL, lock & copy buttons)
│       ├── ConfirmDeleteDialog.qml # Typed exact-count confirmation before irreversible deletion
│       ├── LockManagerDialog.qml   # Dedicated bulk lock manager (multi-line paste, txt/csv/json import, export, search)
│       └── LogDrawer.qml           # Bottom OverlayDrawer for activity logs
├── android/
│   ├── AndroidManifest.xml
│   ├── res/mipmap-xxxhdpi/ic_launcher.png
│   └── src/io/github/openorbital/
│       ├── PlatformBridge.java     # WakeLock + FLAG_KEEP_SCREEN_ON + WebView login JNI bridge
│       └── WebLoginDialog.java     # Full-screen Android WebView social/web login dialog (clears cookies/storage on close)
├── packaging/
│   ├── linux-build.sh
│   ├── android-build.sh            # Podman/Docker containerized arm64-v8a APK build via KDE Qt6 Android image
│   └── openorbital.desktop
└── tests/                          # Offline QtTest suite with in-process MockNetworkAccessManager
```

---

## Core Invariants & Safety Rules (Do Not Break)

1. **Zero Auto-Persistence (In-Memory Only):** Credentials, session cookies (`QNetworkCookieJar`), and the delete-lock list all live strictly in memory and are discarded on exit. Disk writes happen ONLY on explicit user export actions (backup JSON/CSV or lock list `.txt` export). `LoginPage.qml` clears the password input immediately upon submit.
2. **No Redirects on Delete:** `OrbiClient::makeDeleteRequest` enforces `QNetworkRequest::ManualRedirectPolicy`. Orbi answers an expired session with a `3xx` redirect to login; any `300..399` response must be classified as `ActionStatus::Failed` (counting toward `MAX_CONSECUTIVE_FAILURES = 3`), never followed into a `200`.
3. **Orbi Endpoints:**
   - Login: `POST https://login.orbi.kr/login` (`application/x-www-form-urlencoded`, `X-Requested-With: XMLHttpRequest`) followed by `GET https://orbi.kr/` to extract `uid` (`imin`).
   - Timeline: `GET https://orbi.kr/api/v1/user/{uid}/timeline?offset={offset}[&limit=30]` (one-time fallback dropping `limit` if refused; `limit` probe skipped in Safe Mode).
   - Delete: `POST https://orbi.kr/delete/{unpadded_post_id}` (HTTP `DELETE` returns 405).
4. **3-Layer Delete-Lock Protection:**
   - Normalized to unpadded numeric IDs (`00080577654`, `80577654`, and `https://orbi.kr/00080577654/...` all normalize to `80577654`).
   - Kept strictly in memory (no count cap; scales to thousands of entries; explicit `.txt`/`.csv`/`.json` import and `.txt` export only).
   - **Layer 1 (`PostListModel`):** Locked rows are automatically unchecked and unselectable in Delete Mode (still selectable in Backup Mode).
   - **Layer 2 (`AppController::startDelete`):** Filters out locked IDs before dispatch.
   - **Layer 3 (`BatchDeleter::dispatchCurrentRow`):** Hard guard before any HTTP POST; returns `ActionStatus::Skipped`.
   - **300+ Locks Fetch Behavior:** In Delete Mode, `TimelineFetcher` excludes locked posts from counting toward `MAX_FETCH_POSTS = 300` (bounded by `MAX_PAGES = 200`), so users with 300+ locked posts can still reach deletable posts further down their timeline.
5. **Conservative Limits & Pacing:**
   - `MAX_BATCH = 300`, `MAX_FETCH_POSTS = 300`, `MAX_CONSECUTIVE_FAILURES = 3`.
   - Delete pacer: AIMD `500ms..8000ms` (backoff `4x`, recover after 5 clean rows); Safe Mode fixed `2000ms`.
   - Timeline pacer: AIMD `150ms..8000ms`; Safe Mode fixed `500ms`.
   - `429` cooldown respects RFC 9110 `Retry-After` (numeric or HTTP-date, clamped to `[5s, 300s]`), falling back to user setting (`[5s, 600s]`, default `60s`), with `RATE_LIMIT_RETRIES = 2` on deletes and `LIST_RATE_LIMIT_RETRIES = 5` on timeline reads.
6. **Export Format:** `Exporter` writes both pretty UTF-8 `.json` and UTF-8 BOM (`\xEF\xBB\xBF`) RFC 4180 `.csv` so Korean text opens cleanly in Excel.

---

## Qt 6 / Kirigami 6 UI Conventions & Pitfalls

- **Dark/Light Icon Tinting (`org.kde.desktop` vs `Kirigami.Icon`):**
  - `org.kde.desktop`'s `KQuickStyleItem` ignores `iconColor` for `qrc:/` SVGs, causing black icons on dark themes.
  - **Fix:** For custom `Controls.Button` and `Controls.ToolButton`, render bundled `*-symbolic.svg` icons via `contentItem` using `Kirigami.Icon { isMask: true; color: Kirigami.Theme.textColor }` (wrapped in an `Item` inside `ToolButton` so the icon stays `16–18px` instead of stretching to the button bounds).
  - For `Kirigami.Action` items inside `ActionToolBar` / dialogs, use Breeze theme `icon.name` (`*-symbolic`) on Linux desktop (`!appController.isAndroid`) and bundled `icon.source` on Android.
- **Custom `contentItem` Button Padding:** `org.kde.desktop` `Controls.Button` has `0` default horizontal padding when `text` is omitted in favor of a custom `contentItem`. Always set explicit `leftPadding`, `rightPadding`, `topPadding`, `bottomPadding` on buttons with custom `contentItem`.
- **`GlobalDrawer` Padding, Handle & Non-Modal Close Bug:**
  - `Kirigami.GlobalDrawer`'s `header` and `footer` span edge-to-edge with `0` padding (wrap in `Controls.Control` with `Kirigami.Units.largeSpacing` margins).
  - Its built-in `handleVisible` auto-hides whenever `!modal && drawerOpen`, so we set `handleVisible: false` and render an always-visible `≡` sidebar toggle button in `LoginPage.qml` and `PostsPage.qml` `titleDelegate`.
  - **Upstream Kirigami `OverlayDrawer` bug:** Closing a drawer while `modal: false` leaves `position = 1` once the exit animation stops (`OverlayDrawer.qml:376`), causing `AbstractApplicationWindow` to keep a blank left margin void (`width * position`) while the drawer is hidden. **Fix:** Bind `modal: !root.wideScreen || !root.sidebarPinned` so hiding the desktop sidebar switches `modal` to `true` (immediately clearing `leftMargin` to `0`) and never closes a non-modal drawer.
- **Avoid Property Shadowing:** `Controls.ItemDelegate` inherits `QQuickAbstractButton.checked` (final), so the post model exposes `isChecked` instead of `checked`.
- **Avoid Theme Self-Binding:** Toggle `Kirigami.Theme.inherit: !condition` instead of binding `Kirigami.Theme.highlightColor` to itself.

---

## Build, Test & Lint Commands (openSUSE Tumbleweed)

### Prerequisites
```bash
sudo zypper install 'cmake(Qt6Core)' 'cmake(Qt6Gui)' 'cmake(Qt6Widgets)' \
  'cmake(Qt6Network)' 'cmake(Qt6Qml)' 'cmake(Qt6Quick)' \
  'cmake(Qt6QuickControls2)' 'cmake(Qt6Svg)' 'cmake(Qt6Test)' \
  'cmake(Qt6WebEngineWidgets)' 'cmake(KF6Kirigami)'
```

### Build & Run Tests
```bash
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### QML Static Lint & Headless Startup Check
```bash
qmllint6 -I /usr/lib64/qt6/qml -I build src/qml/*.qml 2>&1 | grep -E '^(Warning|Error):' | grep -v '\[unqualified\]'
QT_QPA_PLATFORM=offscreen timeout 2 ./build/openorbital
```

### Run App
```bash
./build/openorbital        # Kirigami GUI
./build/openorbital --cli  # Headless CLI smoke test
```

### Build Android APK (Phase 2 — requires `podman` or `docker`)
```bash
bash packaging/android-build.sh
```


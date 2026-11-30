# openORBItal (v0.4.0)

내 `orbi.kr` 계정의 글을 목록으로 조회하고, 선택하여 **JSON/CSV 백업**하거나 안전하게 **일괄 삭제**하는 **C++20 + Qt 6 + Kirigami** 크로스플랫폼 앱입니다.

## 주요 기능

- **크로스플랫폼 단일 코드베이스**: Linux 데스크톱, Android, macOS 지원 (Kirigami 반응형 UI)
- **일반 로그인 + 소셜 / 웹 로그인**:
  - 일반 아이디/비밀번호 로그인
  - 내장 브라우저 기반 소셜 / 웹 로그인(Apple·카카오·네이버 및 캡차·2단계 인증 계정 지원)
  - 데스크톱은 비공개(off-the-record) `Qt6WebEngineWidgets`, Android는 네이티브 `WebView` 사용 후 종료 시 쿠키·캐시·저장소 즉시 파기
  - *(Google·Facebook은 제공자 정책상 내장 브라우저 로그인이 제한될 수 있습니다.)*
- **메모리 전용 세션 (Zero Auto-Persistence)**: 아이디/비밀번호, 세션 쿠키, 삭제 잠금 목록을 디스크나 외부 서버에 자동 저장하지 않습니다.
- **3단계 삭제 잠금 보호**: 글 번호/URL 일괄 붙여넣기 및 `.txt`/`.csv`/`.json` 가져오기·내보내기를 지원하며, UI·컨트롤러·삭제 엔진 3중 가드로 잠긴 글 삭제를 원천 차단합니다.
- **안전한 삭제 제어**: 삭제 요청 리다이렉트 차단(`ManualRedirectPolicy`), 429 `Retry-After` 자동 대기·재시도, AIMD 적응형 속도 조절 및 안전 모드, 모의 실행(Dry-run), 삭제 전 개수 직접 입력 확인.

## 소스에서 빌드 (Linux / openSUSE Tumbleweed)

```bash
sudo zypper install 'cmake(Qt6Core)' 'cmake(Qt6Gui)' 'cmake(Qt6Widgets)' \
  'cmake(Qt6Network)' 'cmake(Qt6Qml)' 'cmake(Qt6Quick)' \
  'cmake(Qt6QuickControls2)' 'cmake(Qt6Svg)' 'cmake(Qt6Test)' \
  'cmake(Qt6WebEngineWidgets)' 'cmake(KF6Kirigami)'

bash packaging/linux-build.sh
```

실행:
```bash
./build/openorbital        # Kirigami GUI
./build/openorbital --cli  # 헤드리스 CLI 점검 모드
```

## 패키징 (v0.4.0)

```bash
# RPM (openSUSE / Fedora 로컬 rpmbuild)
bash packaging/build-rpm.sh

# DEB (Podman Debian Trixie 컨테이너)
bash packaging/build-deb.sh

# AppImage (Podman + linuxdeploy)
bash packaging/build-appimage.sh

# Android APK (Podman KDE Qt6 Android 컨테이너)
bash packaging/android-build.sh
```

macOS (`.dmg`) 패키지는 `v*` 태그 푸시 시 GitHub Actions(`.github/workflows/release-macos.yml`)에서 자동 빌드됩니다.

## 라이선스

[GNU General Public License v3.0](LICENSE)

<img src="docs/icon.svg" width="96" alt="">

# DeckCast for rekordbox

[English](README.md) · [한국어](README.ko.md) · [日本語](README.ja.md)

macOS와 Windows(x64 프리뷰)용 OBS Studio 소스 플러그인입니다. rekordbox의 두 덱을 위아래로 배치하고 곡명, 아티스트, BPM, 키, 남은 시간과 움직이는 파형을 표시합니다. 화면 캡처나 별도의 서버 없이 OBS 안에서 동작합니다.

![OBS 미리보기에서 DJ 장비 영상 위에 표시된 두 덱의 곡 정보와 파형](docs/obs-preview.jpg)

*OBS 미리보기에서 캡처한 화면입니다. [오버레이만 보기](docs/deckcast.png)*

## 설치

### Windows x64 프리뷰

[Windows x64 프리뷰 다운로드](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.4-preview.1/DeckCast-Windows-x64-preview.zip) · [설치 및 동작 확인](windows/INSTALL.md#한국어) · [ZIP 빌드](windows/BUILD.md)

OBS Studio 33.0.1 x64용입니다. Windows UI Automation을 사용하며 파일명이 고유한 로컬 곡의 DAT 및 EXT 분석 파일이 필요합니다. Windows 실기기 연결은 아직 검증하지 않았습니다. 기존 v0.1.3 릴리스는 macOS 전용입니다.

### macOS

**Apple Silicon · macOS 14 이상**에서 사용할 수 있습니다. OBS Studio 33.0.1과 rekordbox 7.3.0에서 테스트했습니다.

1. [DeckCast-0.1.3-macOS-arm64.zip](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.3/DeckCast-0.1.3-macOS-arm64.zip) 파일을 내려받아 Finder에서 압축을 풉니다. 플러그인은 임시 서명되어 있고 Apple 공증은 받지 않았습니다. macOS가 로드를 차단하면 아래 방법으로 직접 빌드할 수 있습니다.
2. 방송과 녹화를 마친 뒤 OBS를 종료합니다. Finder에서 **⇧⌘G**를 누르고 `~/Library/Application Support/obs-studio/plugins/`를 붙여 넣은 뒤 Return을 누릅니다. `plugins` 폴더가 없으면 만듭니다.
3. **DeckCast.plugin**을 이 폴더에 복사합니다. 기존 DeckCast 또는 DeckScope 플러그인은 먼저 폴더 밖으로 옮깁니다. 기존 장면 호환을 위해 같은 소스 ID를 사용합니다.
4. **시스템 설정 → 개인정보 보호 및 보안 → 손쉬운 사용**에서 OBS를 허용하고 OBS를 다시 엽니다. 이 권한은 OBS 전체에 적용되므로 신뢰하는 플러그인만 설치하세요.
5. rekordbox의 **PERFORMANCE → 2Deck Horizontal**에서 분석한 로컬 곡을 로드하고 양쪽 곡명과 시간이 보이게 둡니다. OBS에서 **소스 → + → DeckCast for rekordbox · Decks 1 + 2**를 선택합니다.

설정과 연결 메시지는 OBS 언어를 따릅니다. 기본 언어는 영어이며 한국어와 일본어를 지원합니다.

## 화면 설정

- 소스 크기는 1920 × 360이고 파형 범위는 4~16초입니다. **반투명 배경**을 끄면 배경이 투명해집니다.
- 60fps로 사용하려면 OBS 설정 → 비디오 → 공통 FPS 값에서 60을 선택합니다. 이 설정은 프로필 전체에 적용됩니다.
- 표시가 누락되면 소스 속성을 다시 열어 연결 상태를 확인합니다. 필요하면 rekordbox에서 내보낸 최신 컬렉션 XML을 지정하고 **라이브러리 다시 읽기**를 누릅니다.

## 동작과 한계

- macOS 접근성 API로 rekordbox 메인 창의 덱 제목과 재생 시각을 읽습니다. OBS 프레임 시각에 맞춰 파형을 그리고, 작은 시간 차이는 이동 속도로 보정합니다. 큰 위치 변화는 바로 반영합니다. 0.1초 단위 시계에 의존하므로 일시 정지, 스크래치, 탐색 직후 오차가 생길 수 있습니다.
- 로컬 분석 경로는 `~/Library/Pioneer/rekordbox/share/PIONEER/USBANLZ`입니다. PWV5와 PQTZ를 읽고, 분석 파일을 특정할 수 없으면 XML에 있는 로컬 파일에서 파형을 계산합니다. 이 경우 그리드는 생략됩니다.
- 기본 XML은 `~/Library/Pioneer/rekordbox/rekordbox.xml`입니다. XML이 없으면 분석 파일에서 고유한 파일명과 일치하는 제목을 찾습니다. 아티스트 태그가 없으면 해당 줄이 비어 있습니다. 긴 제목은 줄임표로 표시합니다.
- 최소화, 4덱, 브라우저 전체 화면과 스트리밍 곡은 검증하지 않았습니다. 원본 파일과 데이터베이스에 쓰지 않으며 방송이나 녹화를 시작하지 않습니다.

## 빌드와 테스트

`/Applications/OBS.app`, Xcode Command Line Tools, Python 3가 필요합니다. 프로젝트 폴더에서 `bash build.sh test`를 실행합니다. 첫 빌드에서 OBS Studio 33.0.1과 SIMDe 0.8.2의 공개 헤더를 내려받습니다. 위 설치 2단계부터 `build/DeckCast.plugin`을 사용하세요.

`bash build.sh test`는 합성 데이터로 30·60fps에서 이동량을 비교하고 별도 libobs 환경에서 60fps로 두 덱을 180프레임 이상 렌더링합니다. 실제 라이브러리 테스트는 분석된 로컬 곡과 컬렉션 XML이 있을 때 `DECKCAST_TEST_LIBRARY=1 bash build.sh test`로 실행합니다. 이 경우 `build/preview.png`에 로컬 곡 정보가 들어갈 수 있습니다. 빌드 디렉터리 전체는 Git에서 제외됩니다.

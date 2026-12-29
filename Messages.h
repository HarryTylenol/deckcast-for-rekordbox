// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstring>

namespace ui {
enum class Language { English, Korean, Japanese };
inline Language language(){
    const char *locale=obs_get_locale();
    if(locale && !strncmp(locale,"ko",2))return Language::Korean;
    if(locale && !strncmp(locale,"ja",2))return Language::Japanese;
    return Language::English;
}
struct Message {
    NSString *en, *ko, *ja;
    NSString *operator()(Language lang) const {
        return lang==Language::Korean?ko:lang==Language::Japanese?ja:en;
    }
};
static const Message Show={
    @"Show this source in the OBS preview.",
    @"OBS 미리보기에서 소스를 표시하세요.",
    @"OBSのプレビューでこのソースを表示してください。"
};
static const Message Hidden={
    @"Source hidden.",
    @"소스가 숨겨져 있습니다.",
    @"ソースは非表示です。"
};
static const Message Access={
    @"Allow OBS in System Settings → Privacy & Security → Accessibility.",
    @"시스템 설정 → 개인정보 보호 및 보안 → 손쉬운 사용에서 OBS를 허용하세요.",
    @"システム設定 → プライバシーとセキュリティ → アクセシビリティでOBSを許可してください。"
};
static const Message Reading={
    @"Reading library…",
    @"라이브러리를 읽는 중입니다.",
    @"ライブラリを読み込んでいます。"
};
static const Message SelectXML={
    @"Choose the collection XML exported from rekordbox.",
    @"rekordbox에서 내보낸 컬렉션 XML을 선택하세요.",
    @"rekordboxからエクスポートしたコレクションXMLを選択してください。"
};
static const Message Waiting={
    @"Waiting for rekordbox…",
    @"rekordbox 실행 대기 중",
    @"rekordboxの起動を待っています。"
};
static const Message Window={
    @"Cannot read the main rekordbox window. Check the PERFORMANCE view.",
    @"rekordbox 메인 창을 읽을 수 없습니다. PERFORMANCE 창을 확인하세요.",
    @"rekordboxのメインウインドウを読み取れません。PERFORMANCE画面を確認してください。"
};
static const Message Preparing={
    @"Preparing waveform…",
    @"파형을 준비하고 있습니다.",
    @"波形を準備しています。"
};
static const Message Connected={
    @"Connected decks: %d · Tracks and waveforms found.",
    @"덱 %d개 연결됨 · 곡과 파형을 찾았습니다.",
    @"接続中のデッキ数：%d · 楽曲と波形が見つかりました。"
};
static const Message Files={
    @"Check the analysis data or the local file paths in the XML.",
    @"분석 데이터 또는 XML의 로컬 파일 경로를 확인하세요.",
    @"解析データまたはXML内のローカルファイルのパスを確認してください。"
};
static const Message Load={
    @"Load analyzed tracks in PERFORMANCE → 2Deck Horizontal.",
    @"PERFORMANCE → 2Deck Horizontal에서 분석된 곡을 로드하세요.",
    @"PERFORMANCE → 2Deck Horizontalで解析済みの楽曲をロードしてください。"
};
static const Message Retry={
    @"Cannot read deck data. Reconnecting…",
    @"입력 정보를 읽지 못했습니다. 다시 연결합니다.",
    @"デッキ情報を読み取れません。再接続しています。"
};
static const Message Refresh={
    @"Reopen properties to refresh the connection status.",
    @"설정 창을 다시 열면 연결 상태가 갱신됩니다.",
    @"プロパティを開き直すと接続状態が更新されます。"
};
static const Message XML={
    @"rekordbox collection XML",
    @"rekordbox 컬렉션 XML",
    @"rekordboxコレクションXML"
};
static const Message Span={
    @"Waveform window (seconds)",
    @"파형 범위 (초)",
    @"波形の表示範囲（秒）"
};
static const Message Background={
    @"Translucent background",
    @"반투명 배경",
    @"半透明の背景"
};
static const Message Reload={
    @"Reload library",
    @"라이브러리 다시 읽기",
    @"ライブラリを再読み込み"
};
} // namespace ui

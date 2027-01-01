# DeckCast for rekordbox · Windows x64 preview

Windows 10/11 x64 · OBS Studio 33.0.1 x64 · rekordbox 7
This unsigned preview was cross-compiled on macOS. Live Windows deck detection still needs verification.

## English

1. Quit OBS. Extract the ZIP and copy the entire **DeckCast** folder into `C:\ProgramData\obs-studio\plugins\`. Keep the **bin** and **data** folders together.
2. In rekordbox choose **PERFORMANCE → 2Deck Horizontal**. Load two analyzed local tracks. Leave both deck titles and clocks visible.
3. Start OBS and choose **Sources → + → DeckCast for rekordbox · Decks 1 + 2**. Run both applications at the same privilege level.
4. Check **USBANLZ folder** in source properties. The default is `%APPDATA%\Pioneer\rekordbox\share\PIONEER\USBANLZ`. Select your actual analysis folder if it differs. If a title differs from its filename, select your exported rekordbox collection XML. Click **Reload library** after adding tracks. Reopen properties to check status.
5. Check both waveforms, seek and pause, then compare the BPM and key with each deck after changing tempo and Key Shift. To remove the plugin, quit OBS and remove the copied DeckCast folder.

Windows requires unique filenames with matching ANLZ0000.DAT and ANLZ0000.EXT color waveform data. The XML supplies metadata only. No audio decoding fallback is included. A hidden or inaccessible control in the Windows UI Automation tree may leave a deck blank or show the original BPM or key.

## 한국어

Windows에서 실제 덱 연결 검증이 필요한 미서명 프리뷰입니다.

1. OBS를 종료하고 ZIP을 풉니다. **DeckCast** 폴더 전체를 `C:\ProgramData\obs-studio\plugins\`에 복사합니다.
2. rekordbox에서 **PERFORMANCE → 2Deck Horizontal**을 선택하고 분석된 로컬 곡 두 개를 로드합니다. 두 덱의 곡명과 시간을 보이게 유지하세요.
3. 두 앱을 같은 권한으로 실행하고 OBS **소스 → + → DeckCast for rekordbox · Decks 1 + 2**를 선택합니다.
4. 소스 속성에서 **USBANLZ 폴더**가 실제 분석 경로와 일치하는지 확인합니다. 곡명과 파일명이 다르면 컬렉션 XML을 지정하세요. 곡 추가 후 **라이브러리 다시 읽기**를 누르고 속성을 다시 열어 연결 상태를 확인합니다.
5. 양쪽 파형과 일시 정지, 탐색, BPM 및 키 변경을 확인하세요. 삭제할 때는 OBS를 종료한 후 복사한 DeckCast 폴더를 제거합니다.

파일명이 고유하고 DAT와 EXT 컬러 파형이 모두 있어야 합니다. XML은 메타데이터에만 사용하며 오디오에서 파형을 생성하지 않습니다. Windows에서 덱 정보에 접근할 수 없으면 덱이 비거나 원곡 BPM과 키가 표시될 수 있습니다.

## 日本語

Windows実機でのデッキ接続は未検証です。署名なしのプレビュー版です。

1. OBSを終了してZIPを展開し、**DeckCast** フォルダ全体を `C:\ProgramData\obs-studio\plugins\` にコピーします。
2. rekordboxで **PERFORMANCE → 2Deck Horizontal** を選び、解析済みのローカル楽曲を2曲ロードします。両方の曲名と時間を表示したままにしてください。
3. 両アプリを同じ権限で実行し、OBSで **ソース → + → DeckCast for rekordbox · Decks 1 + 2** を選びます。
4. プロパティの **USBANLZフォルダ** を確認します。曲名とファイル名が異なる場合はコレクションXMLを指定します。曲を追加したら **ライブラリを再読み込み** を押し、プロパティを開き直してください。
5. 波形、一時停止、シーク、BPM、キーの変更を確認します。削除する場合はOBSを終了し、コピーしたDeckCastフォルダを取り除きます。

重複しないファイル名とDAT・EXTのカラー波形が必要です。XMLはメタデータのみに使用し、音声から波形は生成しません。Windowsから情報を取得できない場合、デッキが空欄になったり、元のBPMやキーが表示されたりすることがあります。

[OBS Plugins Guide](https://obsproject.com/kb/plugins-guide)

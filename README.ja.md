<img src="docs/icon.svg" width="96" alt="">

# DeckCast for rekordbox

[English](README.md) · [한국어](README.ko.md) · [日本語](README.ja.md)

DeckCastはmacOS版およびWindows版（x64プレビュー）のOBS Studioでrekordboxの2つのデッキを上下に表示するソースプラグインです。カメラ映像に曲名、アーティスト、BPM、キー、残り時間、スクロールする波形を重ねられます。画面キャプチャや別のサーバーは不要です。

![DJ機材の映像に2つのデッキを重ねたOBSのプレビュー](docs/obs-preview.jpg)

[オーバーレイのみを見る](docs/deckcast.png)

## インストール

### Windows x64 プレビュー

[Windows x64 プレビューをダウンロード](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.4-preview.1/DeckCast-Windows-x64-preview.zip) · [インストールと動作確認](windows/INSTALL.md#日本語) · [ZIPのビルド](windows/BUILD.md)

OBS Studio 33.0.1 x64向けです。Windows UI Automationを使用し、ファイル名が重複しないローカル楽曲のDATとEXT解析ファイルが必要です。Windows実機での接続は未検証です。v0.1.3はmacOS専用です。

### macOS

**Appleシリコン搭載Mac・macOS 14以降**が対象です。OBS Studio 33.0.1とrekordbox 7.3.0で動作を確認しました。

1. [DeckCast-0.1.3-macOS-arm64.zip](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.3/DeckCast-0.1.3-macOS-arm64.zip) をダウンロードし、Finderで展開します。プラグインはアドホック署名済みで、Appleの公証は受けていません。macOSにブロックされた場合は、下記の手順でビルドできます。
2. 配信や録画を終了してからOBSを終了します。Finderで **⇧⌘G** を押し、`~/Library/Application Support/obs-studio/plugins/` を貼り付けてReturnを押します。`plugins` フォルダがなければ作成します。
3. **DeckCast.plugin** をこのフォルダにコピーします。既存のDeckCastやDeckScopeは先にフォルダの外に移してください。既存のシーンとの互換性を保つため、同じソースIDを使っています。
4. **システム設定 → プライバシーとセキュリティ → アクセシビリティ** でOBSを許可し、OBSを開き直します。権限はOBS全体に適用されるため、信頼できるプラグインだけを使用してください。
5. rekordboxで **PERFORMANCE → 2Deck Horizontal** を選び、解析済みのローカル楽曲をロードします。両方の曲名と時間を表示したまま、OBSで **ソース → + → DeckCast for rekordbox · Decks 1 + 2** を選びます。

設定と接続メッセージはOBSの言語に従います。標準は英語で、日本語と韓国語にも対応しています。

## 表示設定

- ソースは1920 × 360で、波形の表示範囲は4～16秒です。**半透明の背景** をオフにすると背景が透明になります。
- 60fpsを使うには **設定 → 映像 → FPS共通値 → 60** を選びます。プロファイル全体に適用されます。
- デッキが表示されない場合は、ソースのプロパティを開き直して接続状態を確認します。必要に応じてrekordboxからエクスポートした最新のコレクションXMLを選び、**ライブラリを再読み込み** を押します。

## 仕組みと制限

- macOSのアクセシビリティAPIでrekordboxのメインウインドウから曲名と再生時間を取得します。OBSのフレーム時刻に合わせて小さなずれを補正し、大きな変化は即座に反映します。時刻は0.1秒単位のため、一時停止、スクラッチ、シーク直後にずれが生じることがあります。
- `~/Library/Pioneer/rekordbox/share/PIONEER/USBANLZ` のPWV5とPQTZを読み取ります。解析ファイルを特定できない場合はXMLのローカルファイルから波形を計算し、ビートグリッドは省略します。
- 標準のXMLは `~/Library/Pioneer/rekordbox/rekordbox.xml` です。XMLがない場合は解析データ内の重複しないファイル名と曲名を照合します。アーティストタグがない場合は空欄になり、長い曲名は省略されます。
- 最小化、4デッキ、ブラウザの全画面表示、ストリーミング楽曲は未検証です。楽曲ファイルやデータベースの変更、配信・録画の開始は行いません。

## ビルドとテスト

`/Applications/OBS.app`、Xcode Command Line Tools、Python 3が必要です。プロジェクトのルートで `bash build.sh test` を実行します。初回はOBS Studio 33.0.1とSIMDe 0.8.2の公開ヘッダーを取得します。`build/DeckCast.plugin` を使い、インストール手順の2から進めてください。

30・60fpsの移動量と言語設定を検証し、libobsで2デッキを60fpsで180フレーム以上描画します。解析済みのローカル楽曲とコレクションXMLがあれば `DECKCAST_TEST_LIBRARY=1 bash build.sh test` で実際のライブラリもテストできます。Gitの対象外である `build/preview.png` に楽曲情報が含まれることがあります。

# Changelog / 変更履歴

## v0.1.0 — 2026-12-08

- First public version for the M5Stack StopWatch. Built from the `v0.05.19` development baseline. / M5Stack StopWatch 向けの初回公開版。`v0.05.19` 開発版がベースです。
- Animates up to 100 recent OffSeq Mirage observations together, with five-minute refresh, moving lights and arrival ripples. / 直近最大100件の観測を同時に表示し、5分ごとに更新。光の軌跡と到着の波紋を描画します。
- Includes touch rotation, idle spin, zoom and English route endpoint country labels. / スワイプ回転、等倍での自転、ズーム、経路端点の英語国名を実装しています。
- Includes on-device Wi-Fi setup and automatic reconnection to networks that previously delivered observation data. / 本体のタッチ画面で Wi-Fi を設定し、観測データの取得に成功した接続先に自動で再接続します。
- Adds bilingual documentation, a project MIT license, third-party notices and a locally built merged firmware image with a SHA-256 checksum. / 日英の文書、プロジェクトの MIT ライセンス、第三者ライセンス情報、統合イメージと SHA-256 を整備しました。
- Verified flashing and booting the merged image on a CST820 StopWatch using esptool on macOS, and one data refresh with USB disconnected. / macOS の esptool で統合イメージを書き込み、CST820 搭載機での起動と、USB を外した状態でのデータ更新を1回確認しました。

See the [development log](docs/development-log.md) for `v0.00` through `v0.05.19`. / 開発版の履歴と実機確認の詳細は [開発ログ](docs/development-log.md) にあります。

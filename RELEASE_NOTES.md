# CYBER WATCH v0.1.0

[Demo video / デモ動画（6秒）](https://github.com/tsukurugakari/Cyber-Watch/releases/download/v0.1.0/demo.mp4)

## English

The first public release of CYBER WATCH for M5Stack StopWatch animates up to 100 recent OffSeq Mirage observations on a globe and refreshes them over Wi-Fi every five minutes. Swipe to rotate, double-tap or press the blue button to zoom, and use the yellow button to configure Wi-Fi directly on the device. Zooming in shows English country labels for route endpoints.

Download `merged.bin` and `SHA256SUMS` to install the firmware. The release also includes `arduino-esp32-source.tar.gz`, `third-party-licenses.zip` and `demo.mp4`. Flashing the merged image resets saved Wi-Fi settings. See the installation guide for checksum verification, the flash command and factory recovery.

The merged image was flashed with esptool 4.9.0 on macOS, verified after writing and booted on a CST820 unit. The unit returned to `LIVE` after Wi-Fi setup, and one data refresh was verified with USB disconnected. Flashing with M5Burner, pinch-to-zoom on CST9217 hardware, and prolonged battery operation are unverified. A modified Arduino core was rebuilt and relinked successfully. The accompanying notices document the vendor SDK sources, identified I²S patch, radio archives and boot images.

Project-owned code is MIT-licensed. Live observation data is provided by OffSeq Cybersecurity's Mirage under CC BY 4.0. [Installation guide](https://github.com/tsukurugakari/Cyber-Watch/blob/v0.1.0/INSTALL.md) · [Third-party notices](https://github.com/tsukurugakari/Cyber-Watch/blob/v0.1.0/THIRD_PARTY_NOTICES.md) · [OffSeq data terms](https://mirage.offseq.com/data)

## 日本語

M5Stack StopWatch 向け CYBER WATCH の初回公開版です。OffSeq Mirage の直近最大100件の観測を地球儀上でアニメーション表示し、Wi-Fi 経由で5分ごとに更新します。スワイプで回転し、ダブルタップまたは青ボタンでズームします。拡大すると経路端点に英語の国名が表示されます。Wi-Fi は黄色ボタンから本体の画面で設定できます。

書き込みには `merged.bin` と `SHA256SUMS` をダウンロードしてください。対応ソース `arduino-esp32-source.tar.gz`、第三者ライセンス `third-party-licenses.zip`、デモ動画 `demo.mp4` も同梱しています。統合イメージを書き込むと保存済みの Wi-Fi 設定は初期化されます。照合、書き込み、工場出荷時ファームウェアへの復元は書き込みガイドを参照してください。

macOS の esptool 4.9.0 で統合イメージを書き込み、書き込み後の照合、CST820 搭載機での起動、Wi-Fi 再設定後の `LIVE` 表示を確認しました。USB を外した状態でのデータ更新を1回確認しました。M5Burner での書き込み、CST9217 搭載機でのピンチ操作、長時間の電池駆動は実機未確認です。改変した Arduino コアとの再リンクは確認済みです。同梱 SDK のソース、特定した I²S 差分、無線アーカイブ、起動イメージの出所とライセンスを記載しています。

プロジェクト独自のコードは MIT ライセンスです。観測データは OffSeq Cybersecurity の Mirage が CC BY 4.0 で提供しています。 [書き込みガイド](https://github.com/tsukurugakari/Cyber-Watch/blob/v0.1.0/INSTALL.md) · [第三者ライセンス](https://github.com/tsukurugakari/Cyber-Watch/blob/v0.1.0/THIRD_PARTY_NOTICES.md) · [OffSeq データ利用条件](https://mirage.offseq.com/data)

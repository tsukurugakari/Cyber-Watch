# CYBER WATCH

M5Stack StopWatch に、公開セキュリティ観測データを回転する地球儀で表示するファームウェアです。

Firmware for the M5Stack StopWatch that visualizes public security observations on a rotating globe.

Author / 作者 · **tsukurugakari**

[日本語](#日本語) · [English](#english) · [Installation / 書き込み](INSTALL.md) · [Changelog / 変更履歴](CHANGELOG.md)

<img src="docs/media/cyber-watch-live.jpg" width="560" alt="CYBER WATCH on an M5Stack StopWatch showing a globe with 100 live observations">

[Demo video / デモ動画（6秒）](https://github.com/tsukurugakari/Cyber-Watch/releases/download/v0.1.0/demo.mp4)

## 日本語

### できること

- OffSeq Mirage の公開 API から過去24時間分の候補を取得し、重複を除いた直近最大100件を同時に描きます。Wi-Fi に接続できていれば、PCを外しても本体が5分ごとにデータを更新します。
- 発信元から観測先へ光が進み、到着点で波紋が広がります。両端は、都市名を国コードと照合できれば都市、国だけ特定できれば首都または行政中心地に置きます。観測先が不明または両端の座標が同じときは発信元が光ります。
- 地球儀は指1本でスワイプでき、操作を止めると等倍ではゆっくり自転します。ダブルタップまたは青ボタンで1倍・1.75倍・2.5倍を切り替えます。1.5倍以上では経路の端点に英語の国名を表示します。
- 黄色ボタンで `Wi-Fi Setup` を開きます。2.4 GHz のネットワークを一覧で選ぶか `Enter SSID` から手入力し、画面のキーボードでパスワードを入力して `Connect` を押します。オープンネットワークのパスワード欄は空欄にします。観測データの取得まで成功した接続先を最大4件記憶し、次回から自動接続します。

<img src="docs/media/cyber-watch-zoom.jpg" width="440" alt="Zoomed globe with English country labels at observation route endpoints">

ズームした地球儀の経路端点と英語の国名。 / Observation routes and English country labels on the zoomed globe.

| 表示 | 意味 |
| --- | --- |
| `DEMO` | Wi-Fi 未設定。架空の軌跡を再生 |
| `OFFLINE` | Wi-Fi 設定済み。この起動中に取得したデータはまだない |
| `LIVE` | 公開 API から取得した観測データを表示 |
| `STALE` | 通信断、取得失敗、またはデータの鮮度低下。最後に取得したデータを表示 |

画面下部に表示件数と、最新の観測時刻 `OBS`、本体での取得時刻 `GET` が出ます。時刻は UTC です。

### 制約と確認状況

- 矢印は OffSeq のセンサーで見えた通信の発信元地域と観測先地域を結びます。位置は都市や首都で代表され、攻撃者本人や中継経路の特定には使えません。表示件数は API に有効な観測が少ない場合は100件未満になります。 [OffSeq の観測方法](https://mirage.offseq.com/methodology)
- 画面キーボードでは英数字と用意された記号を入力できます。日本語の SSID は一覧から選択できます。一部の画面端のキーは実機で反応が悪かった報告があり、`v0.1.0` での改善状況は未確認です。
- 開発版 `v0.05.19` までに、CST820 搭載機で起動、地球儀の操作、Wi-Fi 設定、`LIVE` 復帰を確認しました。2点タッチ入力時のピンチ処理は実装・ホストテスト済みで、CST9217 搭載機でのピンチ操作は実機未確認です。都市名付きの経路は模擬データで確認しました。
- `v0.1.0` の `merged.bin` は、CST820 搭載機に esptool で書き込み、ハッシュ照合、起動、Wi-Fi 再設定後の `LIVE` 表示を確認済みです。USB を外した状態でも、取得時刻と最新の観測時刻の更新を1回確認しました。M5Burner での書き込みと長時間の電池駆動は実機未確認です。

### 書き込みと開発

[INSTALL.md](INSTALL.md) に、統合イメージを esptool で書き込む手順、M5Burner の利用条件、PlatformIO でソースからビルドする手順があります。開発版の実機確認記録は [開発ログ](docs/development-log.md) を参照してください。

### データとライセンス

プロジェクト独自のコードは [MIT License](LICENSE) です。地図は主に Natural Earth のパブリックドメインデータを使用しています。公開観測データは OffSeq Cybersecurity の Mirage が CC BY 4.0 で提供しています。個別の出典と依存ライブラリの条件は [第三者ライセンス](THIRD_PARTY_NOTICES.md) を参照してください。 [Natural Earth 利用条件](https://www.naturalearthdata.com/about/terms-of-use/) · [OffSeq データ利用条件](https://mirage.offseq.com/data)

## English

### Features

- The StopWatch fetches candidates from the previous 24 hours through the public OffSeq Mirage API and animates up to 100 recent, unique observations together. With a working Wi-Fi connection, it refreshes the display every five minutes without a computer attached.
- Light travels from the reported source to the observation destination and produces a ripple on arrival. Each endpoint uses a city matched to its country code, or falls back to the capital or administrative center. When both endpoints coincide or the destination is unknown, the source pulses in place.
- Swipe with one finger to rotate the globe. At 1× it slowly spins when idle. Double-tap or press the blue button to cycle through 1×, 1.75× and 2.5×. At 1.5× and above the globe shows English country labels for route endpoints. [Zoomed view](docs/media/cyber-watch-zoom.jpg)
- Press the yellow button to open `Wi-Fi Setup`. Choose a 2.4 GHz network or type one via `Enter SSID`, enter the password on the touchscreen, and tap `Connect`. Leave the password blank for an open network. The device remembers up to four networks that successfully delivered observation data and reconnects automatically.

| Status | Meaning |
| --- | --- |
| `DEMO` | Wi-Fi is unconfigured. Plays synthetic routes |
| `OFFLINE` | Wi-Fi is configured. No data has been fetched since boot |
| `LIVE` | Shows observations fetched from the public API |
| `STALE` | The connection or fetch failed, or data aged out. Shows the last fetched observations |

The footer shows the observation count, the timestamp of the newest displayed observation (`OBS`), and the time the device fetched it (`GET`). Both timestamps use UTC.

### Limitations and verification

- Routes connect source and destination regions reported by OffSeq's sensors. Cities and capitals represent approximate locations. The display cannot identify an attacker or intermediate hops. A smaller valid API result can leave fewer than 100 observations on screen. [OffSeq methodology](https://mirage.offseq.com/methodology)
- The on-screen keyboard offers letters, numbers and a set of symbols. Select Japanese SSIDs from the scan results. Some keys near the edge have been reported as difficult to tap. Their response in `v0.1.0` is unverified.
- Development builds through `v0.05.19` were checked on a CST820 unit for boot, globe controls, Wi-Fi setup and recovery to `LIVE`. The pinch gesture was host-tested with two touch points. Pinch on CST9217 hardware is unverified. Routes with city names were checked using synthetic data.
- The `v0.1.0` `merged.bin` was flashed with esptool, hash-verified, and booted on a CST820 unit. The unit returned to `LIVE` after Wi-Fi setup. One refresh advanced both the fetch time and the latest observation time while USB was disconnected. Flashing with M5Burner and prolonged battery operation are unverified on hardware.

### Install and build

See [INSTALL.md](INSTALL.md) to flash the merged image with esptool, learn the requirements for M5Burner, or build from source with PlatformIO. Hardware checks for development builds are recorded in the [development log](docs/development-log.md).

### Data and licensing

Project-owned code is licensed under the [MIT License](LICENSE). Map data comes primarily from Natural Earth and is in the public domain. OffSeq Cybersecurity provides the public Mirage observation data under CC BY 4.0. See [third-party notices](THIRD_PARTY_NOTICES.md) for individual sources and dependency terms. [Natural Earth terms](https://www.naturalearthdata.com/about/terms-of-use/) · [OffSeq data terms](https://mirage.offseq.com/data)

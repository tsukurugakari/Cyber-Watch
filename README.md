# CYBER WATCH — by つくる係

M5Stack StopWatch 向けのファームウェアです。v0.05.19 は Wi-Fi で OffSeq Mirage の公開観測データを5分ごとに取得し、自転する地球儀上で直近100件の飛行アニメーションを同時に表示します。Wi-Fi は本体のタッチ画面から設定できます。

## ビルドと実機確認

1. リポジトリのルートでビルドします。`PLATFORMIO_CORE_DIR` を指定すると、このプロジェクトの依存パッケージを既存の PlatformIO 環境と独立に管理できます。

   ```sh
   export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
   pio run -e m5stack-stopwatch
   ```

2. StopWatch を Mac に USB Type-C データケーブルで接続します。緑色 LED が点滅するまで電源ボタンを長押しし、離してダウンロードモードに入れます。`pio device list` の一覧から、StopWatch の接続によって現れたポートを特定します。[M5Stack のダウンロードモード手順](https://docs.m5stack.com/ja/core/StopWatch)
3. `<確認済みのポート>` を特定したポート名に置き換えて書き込みます。

   ```sh
   pio run -e m5stack-stopwatch -t upload --upload-port '<確認済みのポート>'
   ```

4. 起動後にポートを再確認します。書き込み後に画面が起動しない場合は、電源ボタンを短く押してリセットします。起動時の中心は日本付近です。操作していなければ初回の観測取得時に最新の観測付近へ移動します。スワイプで回転し、指を離して約3秒経つとゆっくり自転します。
5. 実データの取得を試す場合は、下記の Wi-Fi 設定を行います。シリアルログが必要な場合は、Mac に USB でつなぎ、`pio device monitor --port '<通常起動時のポート>' --baud 115200 --dtr 0 --rts 0` で開きます。

## Wi-Fi と観測データ

1. StopWatch の黄色ボタンを短く押して `Wi-Fi Setup` を開きます。
2. 一覧から 2.4 GHz の Wi-Fi を選ぶか、`Enter SSID` でネットワーク名を手入力して `Next` を押します。日本語を含むネットワーク名は一覧から選びます。
3. 画面のキーボードでパスワードを入力し、`Connect` を押します。`ABC`、`123`、`#+=` で文字種を切り替え、`Show` で入力内容を確認できます。オープンネットワークでは空欄にします。

接続できると設定が保存され、地球儀に戻ります。接続できなければパスワードの入力画面に戻り、保存済みの Wi-Fi 設定で再接続します。`Back` はパスワード入力から SSID 入力へ、SSID 入力からネットワーク一覧へ戻ります。黄色ボタンを押すと Wi-Fi 設定を閉じて地球儀に戻ります。

観測データまで正常に取得できた Wi-Fi は最大4件を記憶します。起動時は最後に取得できた接続先を優先し、使えなければ次の候補を試します。利用中に Wi-Fi が切れた場合も自動で再接続します。既存の設定はファームウェア更新後も引き継ぎます。

### USB から設定する場合

StopWatch を USB で Mac につなぎ、シリアルモニタを閉じてから Finder で `tools/setup_wifi.command` を開きます。ターミナルから手動で起動する場合は、リポジトリのルートで次を実行します。StopWatch が1台だけ接続されていれば、ポートを自動検出します。

```sh
python3 tools/configure_wifi.py
```

Mac のターミナルに出る入力欄へ、SSID とパスワードを入力します。設定済み・記憶済みの Wi-Fi を消して `DEMO` に戻す場合は、Python コマンドに `--clear` を付けます。

| 表示 | 意味 |
| --- | --- |
| `DEMO` | Wi-Fi 未設定。架空の光の軌跡と波紋を再生 |
| `OFFLINE` | Wi-Fi 設定済み。今回の起動で取得した公開データはまだない |
| `LIVE` | 取得に成功した公開観測データを表示 |
| `STALE` | 通信断や取得失敗、またはデータの鮮度低下。最後の取得結果を表示 |

API が返す過去24時間の最大128件から、座標と観測時刻が有効で重複を除いた直近100件を選びます。画面下部には実際の表示件数が出ます。各観測の光が発信元から観測先へ約2.2秒で進み、到着すると波紋が広がります。表側は橙、裏側は淡い青で表示します。同じ経路を共有する観測は、光の位置をずらして表示します。

発信元と観測先はそれぞれ、公開データの都市名を国コードと照合できれば都市の座標、国だけ分かれば首都または行政中心地の座標を使います。両端が同じ座標の場合や観測先を特定できない場合は、発信元で発光します。`OBS` は表示対象の最新観測時刻、`GET` は StopWatch の取得時刻で、どちらも UTC です。データは OffSeq Cybersecurity の Mirage から提供されています。[公開API](https://mirage.offseq.com/developers)／[データ利用条件](https://mirage.offseq.com/data)

## 地球儀の操作

指1本でスワイプすると地球儀が回転します。2点タッチを取得できる StopWatch では、2本の指を広げると拡大し、つまむと縮小します。画面のダブルタップまたは青ボタンで、1倍・1.75倍・2.5倍を切り替えられます。ピンチの範囲は1〜3倍です。

1.5倍以上では、両端が分かる経路について、地球儀の表側にある端点と英語の国名を引き出し線で結びます。近い国のラベルは位置をずらし、表示スペースが限られる場合は観測先として件数の多い国を優先します。同じ国の端点が複数ある場合は、都市名を照合できた端点を優先し、同じ条件なら最新の観測を使います。拡大中は自転が止まり、1倍に戻すと自転が再開します。

## 海岸線データとホストテスト

海岸線、国名、都市の座標は主に Natural Earth の公開データを使用しています。生成済みのデータでオフラインビルドできます。再生成手順は開発ログに記載しています。[海岸線](https://www.naturalearthdata.com/downloads/110m-physical-vectors/110m-coastline/)／[国別データ](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-admin-0-countries/)／[都市データ](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/10m-populated-places/)／[利用条件](https://www.naturalearthdata.com/about/terms-of-use/)

```sh
mkdir -p .pio
c++ -std=c++11 -I lib/M5Globe/src -I lib/CyberEvents/src \
    -I .pio/libdeps/m5stack-stopwatch/ArduinoJson/src tests/test_projection.cpp \
    lib/M5Globe/src/GlobeProjection.cpp lib/M5Globe/src/GlobeMotion.cpp lib/M5Globe/src/GlobeZoom.cpp \
    lib/CyberEvents/src/DemoEvents.cpp lib/CyberEvents/src/ObservationSnapshot.cpp \
    lib/CyberEvents/src/FlightPath.cpp lib/CyberEvents/src/ObservationPlayback.cpp \
    lib/CyberEvents/src/CountryLocation.cpp \
    -o .pio/test_projection
.pio/test_projection
c++ -std=c++11 -I src tests/test_wifi_profiles.cpp src/WifiProfiles.cpp -o .pio/test_wifi_profiles
.pio/test_wifi_profiles
```

開発の全体像と確認状況は [プロジェクト仕様書](docs/CYBER_WATCH_project.md) と [開発ログ](docs/development-log.md) に記録しています。

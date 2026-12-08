# Install CYBER WATCH / CYBER WATCH の書き込み

[日本語](#日本語) · [English](#english) · [Build and merge / ビルドと統合](#build-and-merge) · [Relink with a modified core / 改変したコアとの再リンク](#relink-with-a-modified-core) · [Host tests / ホストテスト](#host-tests)

## 日本語

対象機種は **M5Stack StopWatch（ESP32-S3、16 MB フラッシュ）** です。`merged.bin` を書き込むと保存済みの Wi-Fi 設定は初期化されます。書き込み前に再設定に必要な情報を控えてください。macOS の esptool 4.9.0 で統合イメージを書き込み、CST820 搭載機の起動を確認しました。M5Burner での書き込みは実機未確認です。 [M5Stack StopWatch の仕様](https://docs.m5stack.com/ja/core/StopWatch)

### esptool で書き込む

1. `merged.bin` と `SHA256SUMS` を同じディレクトリに置き、そこから以下を実行します。`merged.bin: OK` が出ることを確認します。

   ```sh
   awk '$2 == "merged.bin"' SHA256SUMS | shasum -a 256 -c
   ```

   Linux で `shasum` がない場合は、パイプの後ろを `sha256sum -c` に置き換えます。Windows では PowerShell の `(Get-FileHash merged.bin -Algorithm SHA256).Hash` を `SHA256SUMS` の該当行と照合します。配布ファイル一式を確認する場合は、同じディレクトリにすべて置いて `shasum -a 256 -c SHA256SUMS` を実行します。

2. Python 環境に `python3 -m pip install esptool==4.9.0` で esptool を導入します。Windows では `py -3` で `python3` を置き換えられます。
3. USB Type-C のデータケーブルで StopWatch をつなぎます。電源ボタンを緑色 LED が点滅するまで長押しし、離してダウンロードモードに入れます。接続前後を比較し、StopWatch のポートを確認します。macOS では `ls /dev/cu.*` で、Windows ではデバイスマネージャーで確認できます。
4. `PORT` を確認したポート名に置き換え、統合イメージを `0x0` に書き込みます。

   ```sh
   python3 -m esptool --chip esp32s3 --port PORT --baud 460800 write_flash 0x0 merged.bin
   ```

5. 書き込み後にハッシュ照合が成功したことを確認します。自動で起動しなければ電源ボタンを短く押します。地球儀が出たら、黄色ボタンから `Wi-Fi Setup` を開き、2.4 GHz の接続先を設定して `LIVE` 表示を確認します。

ポートを開けない場合は、シリアルモニターや M5Burner を閉じ、ダウンロードモードに入れ直してください。転送が途中で失敗する場合は `--baud 115200` で再試行します。 [esptool v4 の書き込み仕様](https://docs.espressif.com/projects/esptool/en/release-v4/esp32s3/esptool/basic-commands.html)

### M5Burner と工場出荷時への復元

CYBER WATCH の M5Burner 配布枠と共有コードは未作成です。将来共有コードが提供された場合は、M5Burner の `Share Burn` でそのコードを使い、ダウンロードモードにした StopWatch のポートを選んで書き込みます。手元の `merged.bin` を直接書き込む場合は、上の esptool 手順を使用してください。 [M5Burner のダウンロード](https://docs.m5stack.com/ja/uiflow/m5burner/intro) · [カスタムファームウェアの配布と共有](https://docs.m5stack.com/ja/uiflow/m5burner/publish)

工場出荷時の状態に戻すには、M5Burner で公式の StopWatch 用ファームウェアを取得して `Burn` を選びます。ダウンロードモードの StopWatch のポートを選び、`Start` で書き込みます。 [M5Stack の StopWatch 復元手順](https://docs.m5stack.com/en/guide/stopwatch/restore_factory)

本体の Wi-Fi を USB から設定することもできます。シリアルモニターを閉じ、リポジトリのルートから `python3 tools/configure_wifi.py` を対話ターミナルで実行します。初期化する場合は `--clear` を付けます。ツールは pySerial を使用します。

## English

This image targets the **M5Stack StopWatch (ESP32-S3, 16 MB flash)**. Flashing `merged.bin` resets saved Wi-Fi settings. Make sure you can set up Wi-Fi again before proceeding. The merged image was flashed with esptool 4.9.0 on macOS and booted on a CST820 unit. The M5Burner workflow is unverified on hardware. [M5Stack StopWatch specifications](https://docs.m5stack.com/en/core/StopWatch)

### Flash with esptool

1. Place `merged.bin` and `SHA256SUMS` in the same directory. Run the command below and check for `merged.bin: OK`. On Linux, you can replace the command after the pipe with `sha256sum -c`. On Windows, compare `(Get-FileHash merged.bin -Algorithm SHA256).Hash` in PowerShell with the matching line in `SHA256SUMS`. To verify every asset, put them all in the same directory and run `shasum -a 256 -c SHA256SUMS`.

   ```sh
   awk '$2 == "merged.bin"' SHA256SUMS | shasum -a 256 -c
   ```
2. Install esptool with `python3 -m pip install esptool==4.9.0`. On Windows, you can substitute `py -3` for `python3`.
3. Connect the StopWatch using a USB-C data cable. Hold the power button until the green LED blinks, then release it to enter download mode. Compare serial ports before and after connecting to identify the StopWatch. On macOS, use `ls /dev/cu.*`. On Windows, use Device Manager.
4. Replace `PORT` with that serial port and flash the merged image at `0x0`.

   ```sh
   python3 -m esptool --chip esp32s3 --port PORT --baud 460800 write_flash 0x0 merged.bin
   ```

5. Check that esptool verified the written data. If the device does not start automatically, briefly press the power button. Once the globe appears, press the yellow button, configure a 2.4 GHz network in `Wi-Fi Setup`, and confirm that the status changes to `LIVE`.

If the port is busy, close any serial monitors or M5Burner and re-enter download mode. If the transfer fails, retry with `--baud 115200`. [esptool v4 flashing reference](https://docs.espressif.com/projects/esptool/en/release-v4/esp32s3/esptool/basic-commands.html)

### M5Burner and factory recovery

A M5Burner listing and share code for CYBER WATCH are pending. If a share code becomes available, open `Share Burn` in M5Burner, enter the code, and choose the StopWatch port while the unit is in download mode. Use esptool above to flash the local `merged.bin` directly. [M5Burner download](https://docs.m5stack.com/en/uiflow/m5burner/intro) · [Custom firmware publishing and sharing](https://docs.m5stack.com/en/uiflow/m5burner/publish)

To restore factory firmware, download the official StopWatch image in M5Burner and choose `Burn`. Select the StopWatch port in download mode and click `Start`. [M5Stack StopWatch factory recovery](https://docs.m5stack.com/en/guide/stopwatch/restore_factory)

For optional USB Wi-Fi setup, close the serial monitor and run `python3 tools/configure_wifi.py` interactively from the repository root. Use `--clear` to reset saved profiles. The tool uses pySerial.

## Build and merge

From the repository root, install and run PlatformIO Core. The release used PlatformIO Core 6.2.0 and the Arduino-ESP32 framework package `3.20017.241212+sha.dcc1105b`. Setting `PLATFORMIO_CORE_DIR` keeps the build dependencies in a project-local cache. [PlatformIO Core installation](https://docs.platformio.org/en/latest/core/installation/index.html)

リポジトリのルートで以下を実行します。公開版のビルドには PlatformIO Core 6.2.0 と Arduino-ESP32 パッケージ `3.20017.241212+sha.dcc1105b` を使用しました。

```sh
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
pio run -e m5stack-stopwatch
```

To build and upload the four images separately, use the command below after entering download mode. This writes the application and boot images separately and leaves the NVS partition outside the write regions. Replace `PORT` first. / NVS にある Wi-Fi 設定を保持して書き込むには、ダウンロードモードにして `PORT` を置き換え、以下を実行します。

```sh
pio run -e m5stack-stopwatch -t upload --upload-port PORT
```

To generate a merged image, use esptool 4.9.0 with the four build components. The raw image includes erased-byte padding across the NVS partition at `0x9000` through `0xdfff`. / 統合イメージには次の4ファイルを使います。NVS 領域 `0x9000`〜`0xdfff` は消去状態のデータで埋められます。

```sh
mkdir -p dist/v0.1.0
build=.pio/build/m5stack-stopwatch
framework=.pio-core/packages/framework-arduinoespressif32

python3 -m esptool --chip esp32s3 merge_bin \
  --flash_mode dio --flash_freq 80m --flash_size 16MB \
  -o dist/v0.1.0/merged.bin \
  0x0 "$build/bootloader.bin" \
  0x8000 "$build/partitions.bin" \
  0xe000 "$framework/tools/partitions/boot_app0.bin" \
  0x10000 "$build/firmware.bin"

(cd dist/v0.1.0 && shasum -a 256 merged.bin > SHA256SUMS)
```

## Relink with a modified core

The `arduino-esp32-source.tar.gz` archive contains the Arduino core and the libraries used by this application, taken from the exact PlatformIO package. First build CYBER WATCH as described above. Copy the installed PlatformIO platforms and packages to an isolated Core directory under `.pio`. The build still uses the original project source and installed user libraries. / 対応ソースアーカイブには、実際の PlatformIO パッケージから取り出した Arduino コアと使用ライブラリが入っています。最初に通常ビルドを行い、PlatformIO のプラットフォームとパッケージを別ディレクトリへコピーします。

```sh
relink_core="$PWD/.pio/relink-core"
mkdir -p "$relink_core"
cp -R .pio-core/platforms .pio-core/packages "$relink_core/"
relink_framework="$relink_core/packages/framework-arduinoespressif32"
tar -xzf dist/v0.1.0/arduino-esp32-source.tar.gz -C "$relink_framework"
```

Make the desired changes under `$relink_framework`, then rebuild into a separate output directory. For the merge step, use `build=.pio/relinked/m5stack-stopwatch`, `framework="$relink_framework"` and `dist/relinked` for the output directory. / `$relink_framework` にあるソースを変更して再ビルドします。統合するときは上の手順で `build` と `framework` を再リンク用の場所に置き換え、`dist/relinked` に出力します。

```sh
PLATFORMIO_CORE_DIR="$relink_core" PLATFORMIO_BUILD_DIR="$PWD/.pio/relinked" \
  pio run -e m5stack-stopwatch
```

## Host tests

After the first PlatformIO build, run these commands from the repository root. / 初回の PlatformIO ビルド後、リポジトリのルートから実行します。

```sh
c++ -std=c++11 -I lib/M5Globe/src -I lib/CyberEvents/src \
  -I .pio/libdeps/m5stack-stopwatch/ArduinoJson/src tests/test_projection.cpp \
  lib/M5Globe/src/GlobeProjection.cpp lib/M5Globe/src/GlobeMotion.cpp \
  lib/M5Globe/src/GlobeZoom.cpp lib/CyberEvents/src/DemoEvents.cpp \
  lib/CyberEvents/src/ObservationSnapshot.cpp lib/CyberEvents/src/FlightPath.cpp \
  lib/CyberEvents/src/ObservationPlayback.cpp lib/CyberEvents/src/CountryLocation.cpp \
  -o .pio/test_projection
.pio/test_projection
c++ -std=c++11 -I src tests/test_wifi_profiles.cpp src/WifiProfiles.cpp -o .pio/test_wifi_profiles
.pio/test_wifi_profiles
```

# msm8916 OpenWrt LCD Dashboard

[English](README.md) | [日本語](README_ja.md)

msm8916 世代のモバイルルータ／車載ルータで使われている 128x128 LCD
（`/dev/fb0`, 32bpp, ST7735R）向けのダッシュボード実装です。

OpenWrt の既存 `lcd-dashboard` と同じファイル I/F とフレームバッファ
インターフェースを使いながら、表示内容を情報優先のレイアウトに置き換えます。
C++20 の標準ライブラリだけで動作し、aarch64 / musl 向けの静的バイナリとして
`/usr/sbin/lcd-dashboard` に差し替えられます。

## UI サンプル

![表示シナリオ比較](docs/lcd-dashboard_comparison.png)

実寸 128x128 の 4 倍拡大プレビュー:

![実寸プレビュー](docs/lcd-dashboard_128_4x.png)

上から順に、次の情報を表示します。

```text
┌──────────────────────────────────────┐
│ Router                    ▂▄▆█     │  ホスト名 + 信号バー
│                                      │
│ NTT docomo                           │  オペレータ（SIM なし・圏外時は赤）
│ ● SIM READY                    3/4   │  SIM／サービス状態 + 信号レベル
│ ───────────────────────────────────  │
│ (WiFi) WiFi AP          2 clients    │  WiFi モード + 接続台数
│ ↓ DL 1.2G              ↑ UL 346M    │  下り／上り累計 + 通信中インジケータ
│ ───────────────────────────────────  │
│ [====] 78%              SMS 2        │  バッテリー + 通知バッジ
│ ───────────────────────────────────  │
│ SSID  Router-Home                      │  フッター 1 行目
│ IP    192.168.8.1                    │  フッター 2 行目
└──────────────────────────────────────┘
```

- **ホスト名**: 実機では `gethostname()`。プレビューでは `state` の
  `hostname=` または `--hostname` で指定します。長い場合は自動縮小し、
  それでも入らない場合は `..` で省略します。
- **オペレータ**: `state` の `operator`。SIM なし・圏外では赤になります。
- **状態行**: `SIM READY` / `NO SIM` / `NO SERVICE` / `INCOMING CALL`。
  右側は信号レベル `0..4 / 4`。
- **WiFi**: `wifi_mode` を `AP` / `STA` として表示し、接続台数を併記します。
- **通信量**: `rx` / `tx` の累計バイトを `B/K/M/G` に丸めて表示します。
  `rx_active` / `tx_active` のとき矢印が青くなります。
- **バッテリー**: `battery` と `charging`。20% 以下は赤、充電中は青＋稲妻。
- **通知バッジ**: `call_active` > `sms_unread` > `missed_calls` の優先順。
- **フッター**: 既存 UCI の `bottom1` / `bottom2` をそのまま使用します。
  既定は `ssid` と `ip` です。
- **通知ポップアップ**: `notify` の `expiry<TAB>text` を解釈し、カードと
  `AUTO-HIDE Ns` を描画します。

### カラーパレット

既存 OpenWrt の `color_top_bg` / `color_bottom_bg` は使いません。濃紺の
背景と、緑・青・アンバー・赤のアクセントに固定しています。

| 用途 | 色 |
| --- | --- |
| 背景グラデーション | `#152832` → `#0B141B` |
| メインテキスト | `#F3F4F6` |
| サブテキスト | `#DAE8ED` |
| 補助テキスト | `#8CA0AA` |
| 区切り線／非アクティブ | `#52626C` |
| グリーンアクセント | `#78D8A2` |
| ブルーアクセント | `#78CAFF` |
| 充電中の稲妻（アンバー） | `#F3C677` |
| 警告（低残量・圏外・着信） | `#F08B84` |

### 小サイズ文字（ビットマップフォント）

128x128 では cap height 7px 以下のベクタストロークが 1px 線に潰れ、
隣のグリフとつながったり、文字の内側が埋まったりします。既定の
`text_mode=auto` では、このサイズ以下を 4x7 / 1-bit のビットマップ
フォントへ自動で切り替えます。

![ベクタ／ビットマップフォント比較](docs/lcd-dashboard_font.png)

- 対象は状態行、WiFi、通信量、バッテリー、バッジ、フッター、通知の見出しと
  カウントダウンです。
- ヘッダのホスト名とオペレータ名はベクタのままです。
- ビットマップ文字は AA 設定に関係なく、常に 1px のハードエッジで描画します。
- `text_mode` は `auto` / `vector` / `bitmap` から選べます。`bitmap` は
  比較用に全文字を強制します。

### 回転

既存 `lcd-dashboard` と同じ `rotation=0/90/180/270` に対応しています。
90 度は時計回り、270 度は反時計回りです。`/dev/fb0` へ書き込むときに
論理フレームを回転させます。

一部のファームウェアでは `lcd-dashboard-collect` が UCI の `rotation` を
`view` へ書き出しません。そのため差し替えバイナリは
`/etc/config/lcd-dashboard` の `main.rotation` を直接読みます。優先順位は
**コマンドライン `--rotation` > UCI `main.rotation` > `view` の `rotation`**
です。

![パネル回転](docs/lcd-dashboard_rotation.png)

### AA（アンチエイリアス）

AA の ON/OFF、エッジ幅、最小線幅を変更できます。既定は
`AA on / softness 0.55px / min-stroke 0.8px` です。

![AA 比較](docs/lcd-dashboard_aa.png)

## ビルド方法

必要なもの:

- C++20 対応の `g++` または `clang++`
- `make`（任意。なくても `build.sh` が直接 `g++` を呼びます）
- Python 3（サンプル画像の再生成を使う場合のみ。標準ライブラリだけ使用）

外部ライブラリのインストールは不要です。

### x64 プレビュー

```sh
git clone https://github.com/tkztkztkz/openwrt-lcd-dashboard.git
cd openwrt-lcd-dashboard

./build.sh
./build/lcd-dashboard-preview --help
```

`./build.sh` は `build/lcd-dashboard-preview` を作成します。Makefile を
直接使う場合:

```sh
make
make test
```

`make` を使わずに直接コンパイルする場合:

```sh
g++ -std=c++20 -O2 -Isrc \
    src/canvas.cpp src/renderer.cpp src/font.cpp src/lcd_state.cpp \
    src/lcd_config.cpp src/lcd_dashboard.cpp src/bmp.cpp src/lcd_main.cpp \
    -o build/lcd-dashboard-preview
```

### 実機用バイナリ（aarch64 / musl / 静的リンク）

msm8916 ファームウェアの target は aarch64（musl）です。`lcd-dashboard` は
`lcd-dashboardd` から定期的に起動される短命プロセスなので、端末へ
libstdc++ を追加しなくて済むよう **fully static** でビルドします。

```sh
# 初回は musl.cc の aarch64 toolchain を .toolchain/ に取得します
./tools/build_device.sh

file build-aarch64/lcd-dashboard
# ELF 64-bit LSB executable, ARM aarch64, ... statically linked, stripped
```

すでに toolchain がある場合:

```sh
TOOLCHAIN_DIR=/path/to/aarch64-linux-musl-cross ./tools/build_device.sh
```

Makefile から直接ビルドする場合:

```sh
PATH=/path/to/aarch64-linux-musl-cross/bin:$PATH make device
```

`CROSS_CXX` を指定して任意のクロスコンパイラを使うこともできます。

```sh
CROSS_CXX=/path/to/aarch64-linux-musl-g++ ./build.sh device
```

### テスト

```sh
./build.sh test
```

以下を確認します。

- `view` / `state` / UCI のパース
- 回転写像（0 / 90 / 180 / 270）
- 128x128 の描画サイズとアクセント色・テキストの存在
- ホスト名、SIM なし、低残量、充電中の表示変化
- 通知オーバーレイ
- BMP ヘッダ、24-bit、サイズ
- 512x512 など別解像度での描画

## プレビューの使い方

`--preview` を付けると `/dev/fb0` の代わりに 24-bit BMP を出力します。
I/O は `preview/` 以下のファイルでシミュレートします。

以下の例では `out/` に出力します。初回はディレクトリを作成してください。

```sh
mkdir -p out

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --output out/lcd-dashboard_4g-lte.bmp
```

BMP を PNG に変換する場合:

```sh
python3 tools/bmp_to_png.py out/lcd-dashboard_4g-lte.bmp /tmp/lcd.png --scale 4
```

`preview/view` の `rotation` と `bottom1` / `bottom2`、`preview/*/state` の
各キーを編集すると、表示を変えて確認できます。UCI 経由の回転・AA を
試す場合は、`--config` に UCI ファイルを指定します。

### シナリオ

`preview/` には次のシナリオが入っています。

| ディレクトリ | 内容 |
| --- | --- |
| `4g-lte` | 接続中の基本例（NTT docomo / 信号 3/4 / 2 clients / 78%） |
| `4g-lte-busy` | `4g-lte` の高負荷バリエーション（KDDI au / 信号 4/4 / 4 clients / 64% / 高トラフィック） |
| `no-service` | SIM なし・圏外 |
| `no-signal` | 信号なし |
| `weak-signal` | 弱電波（赤） |
| `battery-charging` | 充電中（青＋稲妻） |
| `battery-low` | 低残量（赤） |
| `custom-long` | 長いホスト名・SSID・IP |
| `notification` | SMS 通知ポップアップ |
| `incoming-call` | 着信ポップアップ |

モデムは 5G NSA に対応していないため、5G 専用のシナリオは含めていません。

`4g-lte` と `4g-lte-busy` はどちらも SIM あり・4G LTE 接続中です。
`4g-lte` を基本例、`4g-lte-busy` をオペレータ・信号・接続台数・通信量が
異なる高負荷バリエーションとして扱っています。

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte-busy/state \
    --output out/lcd-dashboard_4g-lte-busy.bmp

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/battery-low/state --output out/lcd-dashboard_battery-low.bmp
```

通知は `--notify` と `--now` で再現できます。`--now` を固定すると
カウントダウンが決定的になります。

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/notification/state --notify preview/notification/notify \
    --now 1700000000 --output out/lcd-dashboard_notification.bmp

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/incoming-call/state --notify preview/incoming-call/notify \
    --now 1700000000 --output out/lcd-dashboard_incoming-call.bmp
```

### 回転プレビュー

`--panel-preview` を付けると、実機の `/dev/fb0` に書き込まれる向きで
BMP を回転します。付けない場合は設計どおりの正立フレームになります。

```sh
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --rotation 90 --panel-preview \
    --output out/lcd-dashboard_rotate90.bmp
```

UCI の `main.rotation` を直接読む経路も同じコマンドで確認できます。

```sh
{
    echo "config dashboard 'main'"
    echo "    option rotation '90'"
} > /tmp/lcd-rotation.uci

./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --config /tmp/lcd-rotation.uci \
    --panel-preview --output out/lcd-dashboard_uci-rotate90.bmp
```

### AA とフォント

```sh
# AA OFF（1-bit + 1px 線スナップ）
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa off --output out/lcd-dashboard_aa-off.bmp

# エッジを鋭く / 柔らかく
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 0.35 --output out/aa-035.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --aa-softness 1.0 --output out/aa-10.bmp

# 最小線幅
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --min-stroke 1.0 --output out/min1.bmp

# フォント切替
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode vector \
    --output out/lcd-dashboard_font-vector.bmp
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --text-mode auto \
    --output out/lcd-dashboard_font-auto.bmp

# UCI ファイルを読み込んでプレビュー（CLI が優先）
./build/lcd-dashboard-preview --preview --view preview/view \
    --state preview/4g-lte/state --config preview/render.uci \
    --output out/uci-aa.bmp
```

### サンプル一式の再生成

```sh
./build.sh samples
# または
make samples
```

次のファイルが再生成されます。

```text
out/lcd-dashboard_*.bmp
out/lcd-dashboard_rotate{0,90,180,270}.bmp
out/lcd-dashboard_aa-*.bmp
out/lcd-dashboard_font-*.bmp
docs/lcd-dashboard_comparison.png
docs/lcd-dashboard_rotation.png
docs/lcd-dashboard_aa.png
docs/lcd-dashboard_font.png
docs/lcd-dashboard_128_4x.png
```

`out/` は `.gitignore` 対象です。比較シートの PNG だけをリポジトリに
コミットします。

## 実機へのファイル差し替え

既存の `lcd-dashboardd`、`lcd-dashboard-collect`、init スクリプトは変更
不要です。`/usr/sbin/lcd-dashboard` のバイナリだけを差し替えます。

### 1. 元バイナリを退避

端末側で実行します。

```sh
cp /usr/sbin/lcd-dashboard /usr/sbin/lcd-dashboard.stock
```

### 2. ビルド済みバイナリを転送

ホスト側で実行します。

```sh
scp build-aarch64/lcd-dashboard root@192.168.8.1:/tmp/lcd-dashboard
```

### 3. 置き換え

端末側で実行します。

```sh
chmod 755 /tmp/lcd-dashboard
mv /tmp/lcd-dashboard /usr/sbin/lcd-dashboard
```

### 4. 手動で描画して確認

```sh
/usr/sbin/lcd-dashboard
```

`lcd-dashboardd` は次回の refresh（既定 5 秒）で新しいバイナリを呼びます。
すぐに再描画したい場合:

```sh
/usr/sbin/lcd-dashboard-collect
/usr/sbin/lcd-dashboard
```

### ロールバック

```sh
cp /usr/sbin/lcd-dashboard.stock /usr/sbin/lcd-dashboard
```

## OpenWrt 側の設定

### 既存 I/F との互換性

| 項目 | 対応 |
| --- | --- |
| `/etc/config/lcd-dashboard` | `main.rotation` / `aa` / `aa_softness` / `min_stroke` / `text_mode` を直接読む |
| `/var/run/lcd-dashboard/view` | `rotation`, `bottom1/2` を読む（`color_*` は互換のため受理するが未使用） |
| `/var/run/lcd-dashboard/state` | `lcd-dashboard-collect` の全キーを読む。`hostname=` があれば優先 |
| `/var/run/lcd-dashboard/notify` | `expiry<TAB>text` を読む |
| `/dev/fb0` | 128x128 / 32bpp を `mmap` して描画 |
| 回転 | `0/90/180/270` を既存実装と同じ写像で適用。CLI > UCI > view の順で採用 |
| 色 | ST7735R の BGR 配列に合わせて R/B を入れ替え |
| バックライト | 一切触らない（`lcd-control` の担当のまま） |
| 常駐 | 1 回描画して終了。`lcd-dashboardd` から従来どおり呼ばれる |

`top_left`, `top_right`, `tile1..4` は新しい固定レイアウトでは使いません。
LuCI の回転・フッター設定は反映されますが、色は固定パレットで、
`color_*` は無視します。

### ホスト名

OpenWrt のホスト名は `/etc/config/system` で設定できます。

```sh
config system 'system'
    option hostname 'Router'
```

UCI で変更する場合:

```sh
uci set system.@system[0].hostname='Router'
uci commit system
# 実行中のカーネルホスト名にも反映（または再起動）
hostname Router
```

`lcd-dashboard-collect` は `hostname` を state に書かないため、実機では
`gethostname()` が使われます。collector 側で別の名前を渡したい場合は
`state` に `hostname=$(cat /proc/sys/kernel/hostname)` を追加しても動作します。

### 回転

```sh
# /etc/config/lcd-dashboard
config dashboard 'main'
    option rotation '90'
```

UCI から変更する場合:

```sh
uci set lcd-dashboard.main.rotation='90'
uci commit lcd-dashboard
# 次回の描画から反映。すぐ反映する場合は手動で描画
/usr/sbin/lcd-dashboard
```

- 有効値は `0`, `90`, `180`, `270` です。
- 無効値は無視され、`view` の値（なければ `0`）が使われます。
- 差し替えバイナリが `/etc/config/lcd-dashboard` を直接読むため、
  `lcd-dashboard-collect` が `rotation` を `view` に書かなくても反映されます。
- `lcd-dashboard-ctl --set rotation=...` はファームウェアによって `view` や
  UCI への反映方法が異なります。確実に反映したい場合は `uci set` を使って
  ください。

### AA・フォント

`/etc/config/lcd-dashboard` の `main` セクションに追加します。

```sh
uci set lcd-dashboard.main.aa='on'
uci set lcd-dashboard.main.aa_softness='0.55'
uci set lcd-dashboard.main.min_stroke='0.8'
uci set lcd-dashboard.main.text_mode='auto'
uci commit lcd-dashboard
```

- `aa`: `on` / `off`（`1` / `0` も可）
- `aa_softness`: `0.1` ～ `4.0`（小さいほどシャープ）
- `min_stroke`: `0.0` ～ `4.0`
- `text_mode`: `auto` / `vector` / `bitmap`（既定 `auto`。7px 以下を
  ビットマップ化）
- 差し替えバイナリは `/etc/config/lcd-dashboard` の `rotation` と AA 設定を
  直接読むため、`lcd-dashboard-collect` の変更は不要です。
- `lcd-dashboard-ctl --set` は既存キーだけを検証するため、AA 設定は
  `uci set` で直接変更してください。
- 次の描画（既定 5 秒後）から反映されます。すぐ反映したい場合は
  `/usr/sbin/lcd-dashboard` を実行します。

### フッター

既存 UCI の `bottom1` / `bottom2` をフッターの 2 行として再利用します。

```sh
uci set lcd-dashboard.main.bottom1='ssid'
uci set lcd-dashboard.main.bottom2='ip'
uci commit lcd-dashboard
```

`ssid`, `key`, `ip`, `operator`, `custom1`, `custom2` などを選択できます。
既定は `ssid` と `ip` です。既存設定の `bottom2=key` なら WiFi キーが
表示されます。

### rc.local の設定 Tips

起動直後にフレームバッファコンソールのカーソルが残る、カーネルログが
LCD に流れてダッシュボードが乱れる、という場合は `/etc/rc.local` で
抑制できます。OpenWrt の `/etc/rc.local` は最後の `exit 0` より前に
追記してください。

まず SSH から手動で試す場合:

```sh
# カーソルの点滅を止める
echo 0 > /sys/class/graphics/fbcon/cursor_blink

# VT のカーソル自体を隠す（使用中の VT に合わせる）
printf '\033[?25l' > /dev/tty1

# コンソールへ出すカーネルメッセージを重要度の高いものだけにする
dmesg -n 3
```

`/etc/rc.local` への追記例:

```sh
#!/bin/sh
# ... 既存の設定 ...

# フレームバッファコンソールのカーソルを消す
[ -w /sys/class/graphics/fbcon/cursor_blink ] && \
    echo 0 > /sys/class/graphics/fbcon/cursor_blink
[ -w /dev/tty1 ] && printf '\033[?25l' > /dev/tty1

# コンソールへ出すカーネルメッセージを err 以上に制限する
dmesg -n 3

exit 0
```

- ログレベルは数字が小さいほど重要です（`0=emerg`, `3=err`, `7=debug`）。
  `dmesg -n 3` は `err` 以上だけをコンソールへ出します。`emerg` のみに
  したい場合は `dmesg -n 1`、すべて出す場合は `dmesg -n 7` です。
- これはコンソール出力の抑制であり、カーネルログ自体は消しません。
  `dmesg` や `logread` で後から確認できます。
- `cursor_blink` が存在しないカーネルでは、その行は何もしません。
- `/dev/tty1` がアクティブな VT でない場合、`printf` によるカーソル非表示は
  効かないことがあります。その場合は下の fbcon 切り離しを検討してください。

カーソルがどうしても残る場合は、fbcon 自体を LCD から切り離す方法が
あります。カーソルだけでなくコンソール文字も LCD に出なくなるため、
復旧用に SSH かシリアルコンソールを用意してから試してください。

```sh
# fbcon を /dev/fb0 から外す（LCD はダッシュボード専用になる）
for vtcon in /sys/class/vtconsole/vtcon*; do
    if grep -qiE 'frame buffer|fbcon' "$vtcon/name" 2>/dev/null; then
        echo 0 > "$vtcon/bind"
    fi
done
```

この場合も `lcd-dashboard` は `/dev/fb0` を直接使うため、表示は継続します。
カーソルやコンソール出力を完全に消したい場合の最終手段として使えます。

## 構成

```text
src/
  geometry.hpp      色・点・矩形
  canvas.*          RGB888 のフレームバッファと合成
  renderer.*        ベクタ描画（SDF アンチエイリアス）
  font.*            自作ベクタストロークフォント + 4x7 ビットマップフォント
  lcd_state.*       実機 view/state/notify のパーサ
  lcd_config.*      UCI の描画設定パーサ
  lcd_dashboard.*   実機差し替え版 128x128 レイアウト
  lcd_main.cpp      実機 fb0 / プレビュー BMP の CLI
  bmp.*             24-bit BMP ライタ
preview/
  view              シミュレート用 view（回転・フッター）
  render.uci        シミュレート用 UCI 設定（AA・回転）
  */state           シナリオ別 state
  */notify          通知シナリオ
tests/
  test_lcd.cpp      パース・描画・回転・BMP のテスト
tools/
  bmp_to_png.py               BMP から PNG プレビューを作る補助ツール
  make_aa_comparison.py       比較シート生成の共通処理
  make_lcd_comparison.py      表示シナリオ比較シートを生成
  make_lcd_rotation.py        回転サンプルの比較シートを生成
  make_lcd_aa.py              AA 比較シートを生成
  make_lcd_font.py            ベクタ／ビットマップフォント比較シートを生成
  generate_lcd_samples.sh     サンプル一式を生成
  build_device.sh             aarch64/musl 静的バイナリをクロスビルド
```

## 描画の仕組み

1. `lcd-dashboard-collect` が `view` / `state` / `notify` を更新する。
2. `lcd_main.cpp` がそれらを読み、`LcdState` / `LcdView` を組み立てる。
3. `renderLcdDashboard()` が 128x128 のデザイン座標系で UI を描画する。
4. `Renderer` が角丸矩形・線・円・ポリライン・放射グローを SDF
   （符号付き距離場）で描き、AA 設定に応じてピクセル単位のカバレッジを
   計算する。AA OFF 時は 1-bit 出力にし、`min_stroke` 以下の線を 1px の
   Bresenham 線へスナップする。
5. テキストはサイズに応じて、ベクタストロークフォントと 4x7 の
   ビットマップフォントを自動で使い分ける。
6. 実機では `writeFramebuffer()` が `rotation` を適用し、BGR 順の
   32bpp ワードとして `/dev/fb0` へ書き込む。プレビューでは
   `writeBmp()` が 24-bit BMP として保存する。

ベクタ描画にしているため、128x128 固定のピクセル値を各所に書かず、
1 つのデザイン座標系でレイアウトを表現できます。別解像度へ出力する場合も
同じ描画コードが使えます。

## 制限・今後の候補

- フォントは ASCII のみです。SSID などに非 ASCII が入ると `?` になります。
- 色は固定パレットです。UCI の `color_*` は現状無視します。
- 通信量はレートではなく累計バイトです（collector がレートを出さないため）。
- 部分再描画はせず、毎回 128x128 全体を描き直します（従来と同じ）。
- `top_left` / `tile*` は未使用です。必要なら `renderLcdDashboard()` の
  レイアウトを差し替えるだけで、描画プリミティブはそのまま再利用できます。
- 横長など縦横比が大きく異なるパネルでは、`lcd_dashboard.cpp` の
  レイアウトを差し替えてください。

## 確認済みのこと

- x64 プレビューと aarch64 バイナリ（qemu-aarch64 で実行）がほぼ同じ BMP を
  出力すること（浮動小数点丸めによる最大 1 階調の差のみ）。
- `./build.sh test` でパース・描画・回転・BMP のテストが通ること。
- 4G 接続中（基本・高負荷） / SIM なし / 圏外 / 弱電波 / 充電 / 低残量 /
  通知 / 着信の各シナリオ。
- 0 / 90 / 180 / 270 度のパネル回転プレビュー。

## ライセンス

本プロジェクトは [MIT License](LICENSE) の下で公開されています。

Copyright (c) 2026 __tkz__


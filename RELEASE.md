# X68000版 nano 9.3 クリーンビルド対応版

公開日 2026-12-02。リリースタグは `v9.3-x68k.3` です。

elf2x68k NewlibでビルドしたHuman68k用テキストエディタです。
日本語UI、C/C++の色分け、テキストVRAMの8基本色、スクロールの高速化に対応しています。

今回の版では、次の修正を反映しました。

- `make run` がWindows形式の明示的な相対パスでnano.xを起動します。
- Windows版PythonのCRLF出力でも、C構文の高速照合を有効にします。
- READMEのビルド手順をROOT指定に統一し、必要なツールと短いASCIIパスの条件を明記しました。

## 実行

バイナリZIPの `nano.x` をHuman68kの実行パスにコピーします。
`nano ファイル名` で起動します。日本語UIは環境変数 `LANG=ja_JP` で有効にできます。
設定例 `nanorc` は、必要に応じて使用するドライブの `\ETC\NANORC` に配置します。
履歴の保存先は環境変数HOMEが指す場所の `etc` 配下です。
環境変数やキー操作の詳細はREADME.mdを参照してください。

Windows上での実行用に、修正版run68xを `tools/run68.exe` に同梱しています。
ZIPを展開したディレクトリで `tools\run68.exe .\nano.x ファイル名` を実行します。
run68xのライセンスは `tools/run68-LICENCE` に含まれます。

## ソースからのビルド

リポジトリの `vendor` にビルド時に使ったnano 9.3、NewlibのPOSIXソース、
run68xの元ソースを同梱しています。修正は `port` と `tools` に含まれます。
WindowsのMSYS2 MinGW64シェルで、elf2x68kのNewlibツールチェーン、
Make・Python 3・MinGW64 GCC・tarを使用します。
ツールチェーンをPATHへ追加し、チェックアウトしたディレクトリで実行します。

```sh
export X68_ROOT="$PWD/.deps"
bash tools/restore_sources.sh "$X68_ROOT"
mkdir -p "$X68_ROOT/shared"
make ROOT="$X68_ROOT"
make ROOT="$X68_ROOT" run
make ROOT="$X68_ROOT" deploy
```

`make run` はWindows用run68xをビルドして使用します。
コンパイラは `m68k-xelf-gcc`、68000向けのNewlib環境です。
開発シェルとエミュレータの設定は各利用環境で用意してください。
必要なコマンドやパスの条件はREADME.mdの「ビルドと実行」を参照してください。

## 検証結果と制限

XM6 TypeG / EXPERT / Human68k 3.02 / HIOCSで実行・編集・保存を確認しています。
前回版との178行のCソースの比較では、色判定を2.91秒から2.36秒へ短縮しました。
約48万件の照合でNewlibの正規表現と一致しました。
MSYS2とelf2x68k導入済みの環境で、新規チェックアウト、空のHOME、限定したPATHから
ビルド・起動・配備・make test全体の通過を確認しています。
改行修正後の構文関連・削除テストと起動・配備も再確認し、
LF版とCRLF版から同じ構文テーブルが生成される検査を追加しました。
初回タグのrun68xにはCMPA.W命令のフラグ計算の誤りがあり、保存末尾が欠落する場合がありました。
このリリースでは、アドレスレジスタ全体の32ビット比較となるよう修正しています。
同梱バイナリと `tools/build_run68.py` に修正を反映しました。
CMPA命令のフラグ162ケース、338行の完全保存を含む削除15ケースに加え、
日本語編集・構文・履歴・ロックなどの回帰検証が通過しました。
詳細はTESTING.mdに記録しています。
OS差異による機能制限と既知のファイル名の課題はPORTING.mdを参照してください。

## ライセンス

GNU nanoおよび移植コードはGPL-3.0-or-laterです。COPYINGを参照してください。
Newlibの使用部分の著作権表示はlicensesに、run68xのライセンスは同梱元ソースに含まれます。

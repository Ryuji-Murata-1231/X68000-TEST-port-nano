# HIOCS の導入

2026-12-01、指定された配布ページの **HIOCS 1.10+16**（Y.Nakamura、1993年）を導入しました。

- 配布ページ: http://retropc.net/x68000/software/system/iocs/hiocs/
- 配布アーカイブ: http://retropc.net/x68000/software/system/iocs/hiocs/hiocs16.lzh
- 保存: `E:\X68_DEV\downloads\hiocs16.lzh`
- SHA-256: `d6d8752f7e9eeeedbd8c01a1578c726e3107a733cb5478b460be8718889e6790`
- 展開先: `E:\X68_DEV\sources\hiocs`

## 起動設定

配布物の HIOCS.X、HIOCS.DOC、HIOCSVEC.DOC を変更せず `E:\X68_DEV\shared\SYS` に配置しました。元の説明書は CP932 です。

`E:\X68_DEV\shared\CONFIG.SYS` の ASK68K.SYS 行の直前に、次の行を追加しました。

```text
DEVICE = A:\SYS\HIOCS.X
```

オプションなしで DOS コンソール、テキスト・グラフィック IOCS、マウスの処理を有効にしています。フォントファイルの追加指定はありません。
既存の IOCS.X は起動設定で使用されていません。ASK68K の設定は従来のままです。

WindrvXMboot により XM6 の A: は `E:\X68_DEV\shared` に対応し、その CONFIG.SYS から起動します。XM6 を再起動して適用済みです。今後の起動時にも自動で読み込まれます。

## 確認結果

XM6 TypeG / EXPERT / Human68k 3.02 / ROMVER 10870507 で確認しました。

- HELLO.X の起動時出力と BOOT.LOG の生成。
- IOCS 0f,16,19,20,21,22,23,2f,94,b0,b5 の11ベクタが、導入前の ROM アドレスから HIOCS の RAM 常駐領域に切り替わること。
- ファイルへの標準出力リダイレクトと DOS WRITE。
- nano の描画バックエンドで、英字・半角カナ・「日」「本」の4文字種と64通りの前景・背景色を比較し、描画エラー0。
- nano で日本語コメントを含む C ソースの色分け、F6 検索、Ctrl+C による検索取消、F2 終了。
- nano 終了後のパレット16色、CRTCアクセスモード、BREAKCKモード、全ファンクションキー定義の復元がすべて PASS。

検証ログは `E:\X68_DEV\logs\hiocs`、常駐確認プログラムのソースと実行ファイルは `E:\X68_DEV\projects\hiocs-check` に保存しています。
検証用の AUTOEXEC.BAT 追記は削除し、元の内容へ戻しました。

HIOCS 導入に伴う nano.x の変更はありません。HIOCS は IOCS/DOS を経由する出力を高速化します。nano の VRAM 直接描画や正規表現処理について、この導入による速度改善は測定していません。

## 元へ戻す方法

導入前の CONFIG.SYS、AUTOEXEC.BAT、環境 README、installed-manifest.json は `E:\X68_DEV\backups\hiocs-20261201` に保存しています。

HIOCS だけを無効にする場合は、CONFIG.SYS の `DEVICE = A:\SYS\HIOCS.X` 行を削除して XM6 を再起動します。後日追加した設定がない場合は、バックアップの CONFIG.SYS を復元しても戻せます。

作者の説明に従い ADDDRV/DELDRV による登録・解除は使用しません。詳細なオプション、IOCS.X・CONDRV・FIXER との組み合わせについては同梱の HIOCS.DOC を参照してください。

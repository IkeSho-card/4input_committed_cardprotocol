# 4入力関数に対する追加カード2枚のコミット型プロトコル

このリポジトリには、追加カード2枚を用いて4入力論理関数を計算するコミット型プロトコルを探索するC++プログラムと、その探索結果を収録しています。

本プログラムでは、1回のランダム二等分割カット（Random Bisection Cut; RBC）で複数の部分操作を同時に実行する操作を **MS-プロトコル** と呼びます。MS-プロトコルの適用をBFSの1遷移として探索し、4入力論理関数の222個すべてのNPN同値類についてプロトコルを求めます。

## リポジトリの構成

```text
.
├── README.md
├── src/
│   └── bfs4_2cards_ms_protocol.cpp
├── bin/
│   └── bfs4_2cards_ms_protocol.exe
└── results/
    ├── bfs4_2cards_ms_protocol_summary.txt
    ├── bfs4_2cards_ms_protocol_protocols.txt
    ├── bfs4_2cards_ms_protocol_protocols.csv
    └── bfs4_2cards_ms_protocol_targets.csv
```

| ファイル | 内容 |
|---|---|
| `src/bfs4_2cards_ms_protocol.cpp` | 探索プログラムのC++ソースコード |
| `bin/bfs4_2cards_ms_protocol.exe` | Windows向け実行ファイル |
| `results/*_summary.txt` | 探索条件と結果の概要 |
| `results/*_protocols.txt` | 発見したプロトコルの詳細 |
| `results/*_protocols.csv` | プロトコルの各ステップを記録したCSVファイル |
| `results/*_targets.csv` | NPN同値類ごとの発見状況を記録したCSVファイル |

## コンパイル

C++17に対応した `g++` が必要です。外部ライブラリは使用しません。

### Windows（PowerShell / MinGW-w64）

リポジトリのルートディレクトリで、次のコマンドを実行します。

```powershell
New-Item -ItemType Directory -Force bin, results | Out-Null
g++ -std=c++17 -O3 -Wall -Wextra -pedantic src/bfs4_2cards_ms_protocol.cpp -o bin/bfs4_2cards_ms_protocol.exe
```

### Linux / macOS

```bash
mkdir -p bin results
g++ -std=c++17 -O3 -Wall -Wextra -pedantic src/bfs4_2cards_ms_protocol.cpp -o bin/bfs4_2cards_ms_protocol
```

## 実行

既定の設定では、222個すべてのNPN同値類を対象に探索します。探索結果は `results` ディレクトリに保存されます。

### Windows（PowerShell）

```powershell
.\bin\bfs4_2cards_ms_protocol.exe --output-prefix results/bfs4_2cards_ms_protocol
```

### Linux / macOS

```bash
./bin/bfs4_2cards_ms_protocol --output-prefix results/bfs4_2cards_ms_protocol
```

Windows向けの実行ファイルがリポジトリに含まれている場合は、コンパイルせずに上記の実行コマンドを使用できます。別のOSで実行する場合は、そのOS上でソースコードをコンパイルしてください。

## 出力ファイル

`--output-prefix` に指定した名前に、次の接尾辞を付けた4つのファイルが生成されます。

| ファイル | 内容 |
|---|---|
| `*_summary.txt` | 探索条件、探索状態数、発見したNPN同値類数などの概要 |
| `*_protocols.txt` | 各NPN同値類に対して発見したMS-プロトコルの手順 |
| `*_protocols.csv` | プロトコルの各ステップをCSV形式で記録したもの |
| `*_targets.csv` | NPN同値類ごとの発見状況 |

既定の実行コマンドでは、ファイル名は `bfs4_2cards_ms_protocol_summary.txt`、`bfs4_2cards_ms_protocol_protocols.txt`、`bfs4_2cards_ms_protocol_protocols.csv`、`bfs4_2cards_ms_protocol_targets.csv` となります。

## オプション

利用可能なオプションは、次のコマンドで確認できます。

```powershell
.\bin\bfs4_2cards_ms_protocol.exe --help
```

Linux / macOSでは、実行ファイルのパスを `./bin/bfs4_2cards_ms_protocol` に読み替えてください。

# 4入力Boolean関数に対する追加カード2枚のコミット型プロトコル探索

このリポジトリには、4入力Boolean関数を追加カード2枚で計算するコミット型プロトコルを探索するC++プログラム、実行用バイナリ、および探索結果を収録しています。

探索では、1回のランダム二等分割カット（Random Bisection Cut; RBC）で複数の部分操作を同時に実行する操作を **RBCプロトコル** と呼びます。1回のRBCプロトコルの適用をBFSの1遷移として扱い、4入力Boolean関数の222個のNPN同値類すべてについて、出力コミットメントを得るプロトコルを探索します。

## 1. リポジトリの構成

以下の構成を想定しています。

```text
.
├── README.md
├── src/
│   └── bfs4_2cards_onecut_groups.cpp
├── bin/
│   └── bfs4_2cards_onecut_groups.exe
└── results/
    ├── bfs4_2cards_onecut_groups_summary.txt
    ├── bfs4_2cards_onecut_groups_protocols.txt
    ├── bfs4_2cards_onecut_groups_protocols.csv
    └── bfs4_2cards_onecut_groups_targets.csv
```

| ファイル | 内容 |
|---|---|
| `src/bfs4_2cards_onecut_groups.cpp` | 探索プログラムのC++ソースコード |
| `bin/bfs4_2cards_onecut_groups.exe` | Windows向けにコンパイルした実行ファイル |
| `results/*_summary.txt` | 探索条件、探索規模、発見したNPN同値類などの概要 |
| `results/*_protocols.txt` | 発見した関数に対するプロトコルの詳細な手順 |
| `results/*_protocols.csv` | プロトコルの各ステップをCSV形式で記録したファイル |
| `results/*_targets.csv` | 222個のNPN同値類それぞれの発見状況を記録したファイル |

実際のファイル配置が異なる場合は、以下のコマンド中のパスをリポジトリの構成に合わせて変更してください。

## 2. 探索の概要

### 2.1 初期状態とカード枚数

初期状態では、4個の入力コミットメントと、追加カード2枚からなる1組のFREEペアを用います。

- 入力コミットメント：4組
- 追加カード：2枚（FREEペア1組）
- カード対の総数：5組（合計10枚）
- シャッフル：ランダム二等分割カットのみ

FREEペアは、既知の向きを持ち、サブプロトコルで再利用できるカード対です。通常のBoolean値を保持するコミットメントとは区別して管理します。

### 2.2 RBCプロトコル

RBCプロトコルでは、現在のコミットメントから1つを制御コミットメントとして選びます。残りのカード対を、未使用のまま保持するか、XORプロトコルの入力として1組ずつ使用するか、選択プロトコルの入力として2組ずつ使用するかを指定します。複数の部分操作は、1回のランダム二等分割カットで同時に実行します。

したがって、1回のRBCプロトコルに含まれる部分操作の個数にかかわらず、BFSの1遷移はランダム二等分割カット1回に対応します。

### 2.3 探索対象と正準化

4入力Boolean関数は全部で\(2^{16}=65,536\)個あり、NPN同値類は222個です。既定の設定では、222個すべてを探索対象とします。

探索状態は、保持しているコミットメントが表す論理関数の多重集合として表現します。同じ関数を表すコミットメントが複数存在する場合、その重複も保持します。状態の重複を避けるため、コミットメントの順序、各コミットメントのNOT、および入力変数の置換を同一視して正準化します。NPN同値類の判定では、これらに加えて入力変数の否定も考慮します。

## 3. 動作環境

### 3.1 必要な環境

ソースコードからコンパイルする場合は、C++17に対応したC++コンパイラが必要です。外部ライブラリは使用せず、C++標準ライブラリのみで動作します。

例として、以下の環境で探索を実行しています。

- OS：Windows 11 Pro
- CPU：Intel Core i7-1265U
- メモリ：16 GiB
- コンパイラ：GCC（MinGW-w64等のC++17対応環境）

実行時間や必要メモリは、CPU、メモリ容量、コンパイラ、コンパイルオプションなどによって変わります。

### 3.2 コンパイル済みプログラムを使用する場合

リポジトリに含まれるWindows向け実行ファイルを使用する場合、通常はコンパイルせずに実行できます。PowerShellでリポジトリのルートディレクトリに移動し、次のコマンドを実行してください。

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --output-prefix results/bfs4_2cards_onecut_groups
```

実行ファイルはコンパイルされたOS・CPUアーキテクチャに依存します。Windows向けの`.exe`はLinuxやmacOSではそのまま実行できません。その場合は、各OS上でソースコードからコンパイルしてください。

## 4. ソースコードからのコンパイル

### 4.1 Windows（GCC / MinGW-w64）

GCC（MinGW-w64）がインストールされ、`g++`にPATHが通っていることを確認してください。PowerShellでリポジトリのルートディレクトリに移動し、次を実行します。

```powershell
New-Item -ItemType Directory -Force bin, results | Out-Null

g++ -std=c++17 -O3 -Wall -Wextra -pedantic `
    src/bfs4_2cards_onecut_groups.cpp `
    -o bin/bfs4_2cards_onecut_groups.exe
```

コンパイルが成功すると、`bin`ディレクトリに`bfs4_2cards_onecut_groups.exe`が作成されます。

### 4.2 Linux / macOS

C++17に対応した`g++`または`clang++`を使用してください。例えば、`g++`の場合は次のようにコンパイルします。

```bash
mkdir -p bin results

g++ -std=c++17 -O3 -Wall -Wextra -pedantic \
    src/bfs4_2cards_onecut_groups.cpp \
    -o bin/bfs4_2cards_onecut_groups
```

作成された実行ファイルは、次のように実行できます。

```bash
./bin/bfs4_2cards_onecut_groups --output-prefix results/bfs4_2cards_onecut_groups
```

## 5. プログラムの実行

### 5.1 全222個のNPN同値類を探索する

既定の設定では、全222個のNPN同値類を対象として探索します。WindowsのPowerShellでは次のように実行します。

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --output-prefix results/bfs4_2cards_onecut_groups
```

Linux / macOSでは、次のように実行します。

```bash
./bin/bfs4_2cards_onecut_groups --output-prefix results/bfs4_2cards_onecut_groups
```

`--output-prefix`を指定すると、その後ろに`_summary.txt`、`_protocols.txt`、`_protocols.csv`、`_targets.csv`を付けた4つのファイルが出力されます。上記のコマンドでは、結果は`results`ディレクトリに保存されます。

`results`ディレクトリは、実行前に作成しておいてください。上記のコンパイル例では、ディレクトリも同時に作成しています。

### 5.2 ヘルプの表示

利用可能なオプションは、次のコマンドで確認できます。

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --help
```

Linux / macOSの場合は、実行ファイルのパスを読み替えてください。

## 6. 実行オプション

主なオプションは次のとおりです。

| オプション | 説明 |
|---|---|
| `--help` | 使用可能なオプションを表示して終了する |
| `--max-states N` | 登録状態数が\(N\)に達した時点で探索を停止する。`0`は上限なし |
| `--max-seconds N` | 実行開始から約\(N\)秒経過した時点で探索を停止する。`0`は上限なし |
| `--prune-easy` | 本質的な変数が3個以下の関数を含むクラス、または対称関数を含むクラスを探索対象から除外する |
| `--no-permutation-symmetry` | 入力変数の置換による探索状態の同一視を無効にする |
| `--no-paths` | プロトコル復元用の親状態情報を保存しない。メモリ使用量を抑えられるが、詳細なプロトコル経路は出力できない |
| `--show-paths` | 発見したプロトコルの詳細を標準出力にも表示する |
| `--quiet` | 探索中の進捗メッセージを抑制する |
| `--no-save` | 結果ファイルを保存しない。探索概要は標準出力に表示する |
| `--output-prefix NAME` | 出力ファイル名の共通接頭辞を指定する |

### 6.1 探索時間・状態数に上限を設ける例

状態数を500万個に制限する場合：

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --max-states 5000000 --output-prefix results/test_5m
```

探索時間を1時間に制限する場合：

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --max-seconds 3600 --output-prefix results/test_1h
```

これらの上限によって探索が停止した場合、全222クラスの構成が得られているとは限りません。`_summary.txt`の`Found target classes`と`Search complete`を確認してください。また、上限付きの実行結果は、全222クラスを探索した結果とは区別して扱ってください。

### 6.2 `--prune-easy`を使用する場合

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --prune-easy --output-prefix results/pruned
```

このオプションを指定すると、本質的な変数が3個以下の関数を含むクラス、または対称関数を含むクラスが探索対象から除外されます。したがって、全222個のNPN同値類を対象とする既定の探索とは異なる実験になります。

### 6.3 プロトコル経路を保存しない場合

```powershell
.\bin\bfs4_2cards_onecut_groups.exe --no-paths --output-prefix results/no_paths
```

このオプションでは、親状態への参照を保存しないため、メモリ使用量を抑えられます。一方、各NPN同値類に対する具体的なRBCプロトコルの経路を復元できません。詳細なプロトコルが必要な場合は、このオプションを指定しないでください。

## 7. 出力ファイルの説明

既定の出力接頭辞を`bfs4_2cards_onecut_groups`とした場合、次の4ファイルが生成されます。

### 7.1 `bfs4_2cards_onecut_groups_summary.txt`

探索条件と探索結果の概要を記録するテキストファイルです。主な項目は次のとおりです。

| 項目 | 意味 |
|---|---|
| `Additional cards` | 追加カードの枚数 |
| `Total card pairs` | コミットメントとFREEペアを合わせたカード対の総数 |
| `NPN classes` | 4入力Boolean関数のNPN同値類数 |
| `Target classes` | 今回の実行で探索対象としたNPN同値類数 |
| `Visited states` | 正準化後、重複を除いて登録された探索状態数 |
| `Expanded states` | RBCプロトコル候補を列挙して後続状態を生成した状態数 |
| `Generated one-cut groups` | 状態の展開時に列挙されたRBCプロトコル候補の延べ数 |
| `Found target classes` | 構成できたNPN同値類数／探索対象のNPN同値類数 |
| `Elapsed seconds` | プログラムが計測した探索時間（秒） |
| `Global input-permutation quotient` | 入力変数の置換による状態の同一視が有効かどうか |
| `Path reconstruction` | プロトコル経路の復元情報を保存したかどうか |
| `Search complete` | 探索が目標達成または探索空間の終了まで完了したかどうか |

`Generated one-cut groups`は、展開した各状態から列挙したRBCプロトコル候補の延べ数です。異なる候補の総数や、新規登録された状態数とは異なります。また、既に登録済みの状態に到達する候補も含みます。

ファイル後半には、発見したNPN同値類のクラスID、代表関数、発見時のシャッフル回数（`depth`）が一覧表示されます。探索対象のうち発見できなかったクラスも、`Missing target classes`以下に表示されます。

### 7.2 `bfs4_2cards_onecut_groups_protocols.txt`

発見した各NPN同値類について、プロトコルの具体的な操作手順を記録したテキストファイルです。各クラスについて、主に次の情報が出力されます。

- NPN同値類のクラスIDと代表関数
- 発見された探索状態のIDとRBCプロトコルの適用回数
- 元の入力変数の座標系における出力関数
- 出力関数の代数正規形（ANF）
- 各ステップの制御コミットメント
- 同じRBCプロトコルで同時に実行するXORプロトコル・選択プロトコル
- 各ステップ終了後のFREEペア数と保持しているコミットメント
- 最終的な出力コミットメント

各`Step`は、ランダム二等分割カット1回に対応します。同じ`Step`の中に複数の部分操作が記載されている場合、それらは別々のシャッフルではなく、同一のカットで同時に実行します。

### 7.3 `bfs4_2cards_onecut_groups_protocols.csv`

`protocols.txt`の操作手順をCSV形式で記録したファイルです。1行が、あるNPN同値類のプロトコルに含まれる1回のRBCプロトコルに対応します。主な列は次のとおりです。

| 列名 | 意味 |
|---|---|
| `class_id` | NPN同値類のクラスID |
| `npn_representative` | NPN同値類の代表関数（16進数表記） |
| `found_function_original` | 元の入力変数の座標系に戻した出力関数（16進数表記） |
| `one_cut_depth` | その関数の構成に必要なRBCプロトコルの回数 |
| `step` | 当該プロトコル内でのステップ番号 |
| `anchor` | そのステップの制御コミットメント |
| `pieces` | 同じRBCプロトコルで同時に実行する部分操作 |
| `free_pairs_after` | ステップ終了後のFREEペア数 |
| `commitments_after` | ステップ終了後に保持しているコミットメント |

`pieces`には、XORプロトコルは`XOR(...)`、選択プロトコルは`SEL(...,...)`として記録されます。複数の部分操作がある場合は、同じセル内にセミコロン区切りで記載されます。

### 7.4 `bfs4_2cards_onecut_groups_targets.csv`

探索対象となるNPN同値類ごとの発見状況を記録するファイルです。既定の設定では222行（ヘッダーを除く）になります。主な列は次のとおりです。

| 列名 | 意味 |
|---|---|
| `class_id` | NPN同値類のクラスID |
| `npn_representative` | NPN同値類の代表関数（16進数表記） |
| `found` | 構成できた場合は`1`、できなかった場合は`0` |
| `found_function_canonical` | 探索状態の正準座標系で発見された関数 |
| `one_cut_depth` | 発見時のRBCプロトコルの適用回数 |
| `state_id` | 出力関数が初めて見つかった探索状態のID |

このファイルは、全222クラスが発見されたかどうかを表形式で確認したい場合に便利です。

## 8. 真理値表の表記

プログラムでは、4入力関数を16ビット整数で表現します。入力割当て$(x_1,x_2,x_3,x_4)$に対応するビット位置は

\[
    i=(x_1\ll 3)\,|\,(x_2\ll 2)\,|\,(x_3\ll 1)\,|\,x_4
    =8x_1+4x_2+2x_3+x_4
\]

です。16ビット整数の第\(i\)ビットが、その入力に対する関数値\(f(x_1,x_2,x_3,x_4)\)を表します。

出力ファイル中の`0x....`は、この16ビット真理値表を16進数で表したものです。`Output ANF`は、同じ関数をGF(2)上の代数正規形で表したものです。ANFでは、`^`が排他的論理和、`&`が論理積を表します。

## 9. 探索結果の概要

リポジトリに収録した実行結果では、既定の設定で222個すべてのNPN同値類に対するプロトコルが得られています。

| 指標 | 結果 |
|---|---:|
| NPN同値類数 | 222 |
| 構成できたNPN同値類数 | 222 |
| 登録状態数（プログラム出力名：`Visited states`） | 9,608,532 |
| 展開状態数 | 80,033 |
| 列挙したRBCプロトコル候補数 | 46,401,910 |
| 最長のプロトコル | 4回のRBCプロトコル |
| 探索時間 | 約67.4秒 |

この実行では、Intel Core i7-1265U、メモリ16 GiB、Windows 11 Proの環境で、探索本体に約67.4秒を要しました。実行時間は利用環境によって変わります。

シャッフル回数別に初めて構成されたNPN同値類数は次のとおりです。

| RBCプロトコルの適用回数 | NPN同値類数 | 累計 |
|---:|---:|---:|
| 0 | 1 | 1 |
| 1 | 3 | 4 |
| 2 | 26 | 30 |
| 3 | 151 | 181 |
| 4 | 41 | 222 |

## 10. 探索結果の解釈と注意事項

このプログラムが列挙するのは、本プログラムで定義したRBCプロトコルの操作体系です。したがって、BFSで得られるシャッフル回数は、この操作体系の範囲における最小回数です。Mizuki--Shizuyaモデルで許されるあらゆるカード操作・シャッフルを含むプロトコル全体に対する最小回数を意味するものではありません。

一方、222個すべてのNPN同値類について具体的なRBCプロトコルが得られれば、入力変数の置換・否定および出力の否定によって、任意の4入力Boolean関数についても出力コミットメントを構成できます。

また、状態数や時間の上限を指定して探索を停止した場合、全222クラスを発見していない可能性があります。その場合は、`summary.txt`の`Found target classes`および`Search complete`を確認し、全クラスを発見した実行結果と区別してください。

## 11. 再実行時の注意

- `results`ディレクトリに同じ`--output-prefix`を指定して再実行すると、同名の出力ファイルは上書きされます。
- 別の条件で実験する場合は、`--output-prefix`に異なる名前を指定してください。
- 全クラスのプロトコルを保存する場合は、`--no-paths`を指定しないでください。
- 既定の全222クラス探索を再現する場合は、`--prune-easy`および`--no-permutation-symmetry`を指定しないでください。
- コンパイル済みバイナリとソースコードの対応を明確にするため、公開時にはコンパイルに使用したソースコードの版、コンパイラ名・バージョン、およびコンパイルオプションを記録することを推奨します。

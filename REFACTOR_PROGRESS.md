# リファクタリング進捗

開始点は `codex_issue_#45` の `d493077`。実行期限は未設定。開始時からある Musubu の変更、build/docker/.gitkeep の削除、未追跡のファイルは作業対象と分けて扱う。

| ID | 優先度・状態 | 対象・完了条件・証拠 |
| --- | --- | --- |
| BUILD-01 | 高・COMPLETED | DirectX と Vulkan/OpenGL の CMake で重複していたシェーダー一覧を shaders/ShaderNames.cmake に集約。順番は署名の入力なので保持。CI キャッシュキーにも追加。Windows SDK の FXC と Ninja で変更前後に各8本を生成し、ファイル名と SHA256 がすべて一致。従来順の入力から算出した署名と個別のテスト用ファイルで OpenGL/Vulkan の CMake バンドル利用経路を構成。Ninja で各8本のファイル名・内容の一致を確認（描画テストとは別）。 |
| DOMAIN-01 | 高・COMPLETED | 83e8e39 で追跡1175ファイル、ファイルを含む322ディレクトリ。下記の構成監査と DOMAIN-02 に記録。 |
| SCRIPT-01 | 高・COMPLETED | ブリッジの lib.rs を C ABI と結果の寿命管理に限定し、execution.rs にコンパイル・実行、value.rs に値変換と借用ビューを分離。既存の6関数と repr(C) レイアウトを保持。構造体を実際にコンパイル・実行するテストで名前付き子要素の順序・数値・範囲外の null を確認した。Rust 1.88.0 の cargo fmt --check、cargo test（1件）、cargo clippy --all-targets --no-deps -- -D warnings 成功。Cargo は bridge/Cargo.toml を対象にオフライン・ロック固定で実行。外部 Musubu の既存警告あり。C++ 側との結合検証は VERIFY-01 に含む。 |
| INPUT-01 | 高・COMPLETED | Application のドラッグ・ヒットテスト登録を application/input/model_window_input に分離。Windows の実アプリをビルドし、同じ実装を実システムとテスト用ウィンドウにリンクした。3コールバックを呼び出し、空のモデルで判定が偽になり、所有者を解放した後も弱参照が失効して安全に呼び出せることを確認。 |
| SHELL-01 | 高・COMPLETED | ESH1 のフレーム生成・解析を bypass_shell/protocol に移し、接続の寿命・排他・I/O は ShellConnection に残した。VS 2026 開発環境で Ninja と MSVC による単体プロジェクトの構成・ビルドが変更前後とも成功。生成したライブラリにリンクしたプローブでバイナリの完全一致、全分割位置、連続フレーム、不正ヘッダー・種別・長さ、0・上限・上限超過を確認。 |
| GRAPH-01 | COMPLETED | foundation/algorithm/resolve_dependencies.cpp の重複辺検出で、既に構築中の隣接リストの末尾を利用。ノードごとの一時ハッシュ集合を除去。入力順で successor を追加する不変条件を明記。MSVC 19.52 Release、ICU 74.2 の foundation_runtime_tests が変更前後で成功。連続・非連続の重複辺を同時に含む回帰ケースでも成功。 |
| MODULE-01 | COMPLETED | src/CMakeLists.txt のエンジン登録を一覧化し renderer の二重初期化要求を削除。cmake -P で旧・新の登録先10件と初回初期化順が一致。Windows 実プロジェクトの生成と enishi_engine.exe のリンクに成功。 |
| WEB-01 | NOT_APPLICABLE（ユーザー訂正） | WebAssembly・JavaScript・TypeScript の導入、移行、ブラウザ検証は今回の要件・完了条件から除外する。既存の Rust ブリッジは C++ に静的リンクするネイティブ実装として検証する。 |
| VERIFY-01 | 高・COMPLETED | Windows MSVC Debug、Linux GCC Release、個別試験と静的解析。Windows Python 3.12 で CI inventory 12成功・Unix 限定3件スキップ、チェック対象の実ビルドで35件の登録、実行ファイルと関連引数を確認。 |

BUILD-01 の比較には一時ディレクトリの言語非依存 CMake プロジェクトから enishi_compile_hlsl_shaders を呼び出し、前後の別ディレクトリで `cmake --build <dir> --target shaders` を実行した。実行ファイル・モデル表示の検証はこの比較に含まれない。

Windows の初回調査では VS 2026 開発環境 + Ninja + cl で全体の C++23 機能検査に成功。CMAKE_PREFIX_PATH に既設 vcpkg を指定して ICU を解決。新規オフライン構成は SDL3 ターゲット・ImGui ソース不足で生成失敗。INPUT-01 の単独構文検査も 当初は GLM 不足。下記の追加取得後に解消。Foundation のランタイムスイートは独立して実行できる。

VERIFY-01 追記：既存依存取得を有効にして Windows の一時ビルド先（TEMP/enishi-refactor-app-msvc-ninja）の構成を開始（セッション 12704）。取得した GLM 1.0.3 を使い model_window_input.cpp の MSVC /Zs 検査が成功。Rust staticlib と本物の musubu_bridge.h で C++ ホストをリンク・実行し、構造体の型名、子の順序・名前・値、範囲外の子と null ソースのエラー文字列を確認した。
ASSET-BUILD-01（COMPLETED）：Windows 全体構成で assets_system が libs ディレクトリを PUBLIC リンク対象に含めていたため5ターゲットで警告。ヘッダー検索パスを維持し、リンク対象を miniaudio、foundation、engine_types に限定した。共通テスト有効のオフライン再構成と生成が成功し、この5件の警告が解消。
MODEL-01（COMPLETED）：model_controller.cpp の未使用の make_wall は、追跡ソースで定義が唯一の参照で、公開宣言がなく、生成したデータも破棄していたため削除。Windows 全体リンクと統合テスト成功。
DOMAIN-02（COMPLETED）：追跡中の src/engine/*/src の C/C++ と Objective-C++ の include を23プロジェクト別に集計した。ui→bypass_shell→platform_impl→ui はディレクトリ名で見た辺であり、シェルの実リンク対象 platform_impl_shell は独立しており UI にリンクしていない。engine_types の model_data.h と handle_mapper.h は foundation を直接公開ヘッダーで参照していたが CMake で未宣言。engine_types のみリンクする外部 CMake プローブで修正前の C1083 (foundation/str/str.h) を再現。既存 foundation を PUBLIC に指定後、MSVC Release で同じプログラムがコンパイル・リンク・実行成功。
MODEL-DEPS-01（COMPLETED）：model_controller は公開 API に component、platform、engine_types、foundation、GLM を使用し、実装のログは debug に依存する。インターフェース経由で呼ぶ assets_system と、参照のない animation、skinning_system、ik_system、physics の公開リンクを除去。Release の独立プロジェクトで model_controller だけをリンクし、ModelController の構築と空のモデル一覧取得が成功。Windows CI inventory は15件中12件成功、Unix 専用3件スキップ。Windows のシェル中継テストでパイプ、端末、リサイズ、割り込み、終了を確認した。
VERIFY-01（Windows）：MSVC 19.52 / x64 / DirectX 11 / Debug で全体ビルド成功。Windows SDK の同名の icuuc.lib が選ばれた初回のリンク失敗は、検証用 CMake キャッシュにヘッダーと同一の vcpkg ICU 74.2 の Debug/Release ライブラリを明示して解消。ctest --output-on-failure --no-tests=error は34/34成功（61.58秒）。Release の tools/test_all.py --suite shell_parser --suite effect も2スイート成功。clang-format 18 を新設 C++ 4ファイルに適用し各ファイルの --dry-run --Werror 成功。
VERIFY-01（追加）：同一構成で ENISHI_EFFECT_RENDER_TESTS を有効にして全体を再ビルドし、実ウィンドウの crack_render_tests が成功（11.98秒）。
VERIFY-01（Linux）：WSL の Ubuntu で CI inventory は15/15成功。環境は CMake 3.22.1、GCC 15.2、Python 3.10.12、Cargo 1.95。
TOOLS-01（COMPLETED）：tools/build_all.py がプリセットごとに同一 JSON を再読込・線形検索していたため、1回の読み込みと名前での参照に変更。Windows/Linux/macOS の通常・offline・コンパイラ指定・不正指定の12ケースで、変更前後の標準出力、標準エラー、終了コードがバイト単位で一致した。
VERIFY-01：Windows 統合構成の最終実行35/35成功（55.59秒）。Linux は未指定 c++ が gcc-15 を指していたため CXX=/usr/bin/g++-15 として再検証し、Release のシェルパーサー、effect、Foundation 4件、engine_handles、vrm_json の8スイート成功。別途 Linux 実行ファイル enishi-shell でパイプ・PTY の入出力、終了コードとイベント通知が一致した。
D3D11-VIEW-01（COMPLETED）：ResourceManager（1240行）のビュー生成を directx11/resource/view/ImageViewFactory に分離。4種類で重複していた configurable ハンドルの登録・エラー処理を集約。公開 API とリソース所有者を維持。変更前の実装と新実装をそれぞれ実際の Direct3D 11 WARP デバイスにリンクし、RTV・DSV・SRV・UAV の作成、未知のビュー種別と不適合な深度画像に対する RTV 作成の失敗を両方で確認した。新設2ファイルの clang-format チェック成功。
BUILD-01（Linux 実検証）：CI の .github/shaders から実際の DXC、SPIRV-Cross、spirv-val で Vulkan/OpenGL の各8シェーダーを生成。EGL / Mesa llvmpipe で shadow、skinning、crack の3描画スクリプトが成功。
PMX-01（高・COMPLETED）：pmx/conversion に材質とテクスチャ取得、剛体・ジョイント・ソフトボディの変換、共用のベクトル変換を分離。入力検証、アドオン追加順、パス重複排除、失敗時のエラーを保持。MSVC Debug でアプリ再リンク、pmx_tests、bone_layer_tests、physics_runtime_tests が全て成功。新規5ファイルの clang-format 検査成功。
検証基準：D3D11-VIEW-01 後の Windows Debug は35/35成功（67.36秒）。PMX 分離前の Linux GCC 15 Release で pmd、pmx、vrm、morphs、materials、animation、bone_layers、ik が全て成功。
PMX-TEST-01（COMPLETED）：PMX と bone_layers が個別に列挙していた変換実装5件を assets_system/tests/pmx/ConversionSources.cmake に集約。Windows 全体再ビルドと ctest -R "pmx_tests|bone_layer_tests|physics_runtime_tests" が3/3成功（34.96秒）。
GL-TEST-01（COMPLETED）：共通の WGL・CGL・EGL、診断、検査、描画リソースを renderer/tests/opengl/support に集約。crack → shadow → skinning のテスト間 import を解消。既存の起動パスとモデル専用設定を保持。Python 24ファイルの構文検査、Linux EGL コンテキスト6件と生成した GLSL の shadow・skinning・crack の実描画が成功。Windows DirectX 統合構成でも PMX-TEST-01 後の35/35成功（94.67秒）。
GL-TEST-02（COMPLETED）：gl_resources.py でコンパイル、リンクと失敗ログを共通化。Transform Feedback の varying 指定順とフラグメント単独検査を維持。Linux Mesa EGL の3描画テストが再度成功。
SHELL-02（中・COMPLETED、d5182dc）：バッチごとに受信済み部分を1回削除。TEMP/enishi-refactor-shell の probe.exe は全分割位置、バイナリ、不正フレーム以降の残り、長さ境界で前後とも成功。MSVC /O2 の batch.exe（1バイト入力1600件と未完の3バイトを1500回）の3回中央値は791.99 → 217.31 ms。
GRAPH-01（追加）：MSVC /O2、重複辺あり、総ノード262144で毎回全要素の順序を照合。3回中央値は16ノードで1334.36 → 433.62 ms、4096ノードで1020.33 → 937.02 ms。並行ビルド中の参考値。
SHELL-03（中・COMPLETED）：MSVC /analyze:only の12翻訳単位中 ShellConnection::receive の既存 C6262 を解消。16 KiB のスタック配列からのコピーを廃止し、接続の pending に直接受信。受信した接続はバッファ容量を保持する。TEMP/enishi-refactor-shell の loop.exe で無入力、最大長の分割受信、後続フレーム、切断を前後とも確認。シェル2単位の再解析で警告なし。Windows 全体再ビルドと CTest 35/35成功（50.05秒）。Unix 専用 test_shell_relay.py を cmd で誤実行し printf が失敗。CI 指定の test_shell_terminal_windows.py で入出力、リサイズ、割り込み、終了が成功。
VERIFY-01（継続）：Linux の PMX・bone_layers は共通化後も成功。WSL の全体ビルドは旧プロセス終了を確認し、セッション21879で再開したが Rust の追加コンポーネント取得で終了。1.88.0 minimal で静的ライブラリ生成に成功。その後、旧ビルド一覧で削除済み空ファイルを参照したため再構成。前回は実装と検証の進展あり、停滞0回。
API-01（中・COMPLETED、15ヘッダーを変更前と照合し属性以外一致。Windows 全体ビルドと35/35成功、82.05秒。Linux の新 enishi-shell も PTY とパイプで成功）：GCC が警告する void 返却の virtual 関数16宣言の無効な属性のみ除去。戻り値がある宣言を保持し、差分比較と再ビルドで検証する。
PMX-02（高・COMPLETED、5検証ブロックの処理と文字列順序は旧版と一致。Windows 全体ビルドと PMX・bone_layer・physics_runtime の3/3成功）：検証を pmx_validation.h/.cpp に独立させて loader への逆依存を解消。公開 validate とエラー順序を保ち、PMX・ボーンのテストで照合する。
VMD-01（中・COMPLETED、Windows 全体ビルドと animation_runtime、pose、cursor の3/3成功。clang-format 検査成功）：FrameConverter の別ソースにあった IK とモーフの変換を専用ヘッダーと実装へ分離。3種類のキーフレームを全コピーする重複ソートをインデックス順序に集約し、同フレームの優先順を検証する。
VMD-TEST-01（中・COMPLETED、49cfca3、Windows animation_runtime_tests 成功。4テストの前方宣言を対応ヘッダーに置換）：同一フレームのモーフと IK で後勝ち、重複排除、入力順の保持を検証。
PHYSICS-01（中・COMPLETED、Windows 再リンク、physics_runtime_tests と bone_layer_tests の2/2成功。既存の C4458 は別対応）：PhysicsWorld の実装を1対1に戻し、ジョイントの付け外し条件とインパルスの検証・適用を専用関数に分離。既存 physics_runtime_tests の無効ハンドル、表示切替とインパルスで照合する。
PHYSICS-02（中・COMPLETED、MSVC 再ビルドで C4458 消失、2/2成功）：地面の衝突フィルターの構築時に所有先と同名のローカル変数が隠蔽する C4458 を解消し、物理テストで動作確認。
BUILD-02（中・COMPLETED、Windows 全体リンクと35/35成功、59.25秒）：定義がなく明示参照もない5翻訳単位を除外。ヘッダーは維持。アプリ全体のリンクと全テストで確認。
PLAYBACK-01（中・COMPLETED、Windows 全体ビルド、animation_runtime・pose・cursor の3/3成功）：再生準備を ECS から独立させ、失敗時の既存コントローラー保持とファイル再生を model_motion_tests で確認する。
VMD-02（高・COMPLETED、Windows 35/35成功、90.10秒）：MSVC /O2 の5万キー比較でインデックス版のモーフの中央値が6.16 → 8.05 ms。番号を比較用にキャッシュした最終版と元の全コピー方式を TEMP/enishi-vmd-compare/benchmark.exe で各5回比較。中央値はボーン16.569 → 5.719、モーフ6.332 → 5.523、IK 21.687 → 5.482 ms。キーあたりの並べ替え対象は各111、23、40バイトから16バイトになり IK 配列の複製も不要。時刻と同時刻内の順序を全件確認。並行ビルド時のソート単体の参考値。

## 構成と依存方向の監査

- ルートの CI、コンテナ、設定、tools、src/shader は既存の役割を維持。バンドル署名とビルドプリセットの選択は BUILD-01、TOOLS-01 で照合。外部サブモジュールとユーザーの未追跡ファイルは書き換えていない。
- src は Application から input を分離。engine の foundation と engine_types は基盤とデータ契約、component と ecs は状態とその格納、sub_system と platform は抽象 API。foundation に他のエンジン実装の直接 include はない。
- assets_system は読み取り・検証・変換、model_controller は組み立て、animation・ik_system・skinning_system・physics・collider は時系列、骨、物理、判定を扱う。core には登録や更新時の協調を残す。PMX の検証と VMD の順序処理はデータから独立に呼べる。
- renderer はバックエンドのリソースと描画、render_pass はパス構築と実行、effect は効果の状態、platform_impl はウィンドウや OS 入出力。debug はログと再生支援。renderer/common の内容は変換、アップロードとリソースアクセスに限定。
- ui、bypass_shell、script は操作、端末中継、言語実行を分担。Windows build.ninja の生成依存は platform_impl → ui → bypass_shell → platform_impl_shell で止まり、最後のターゲットに UI への辺はない。test_support は共通の失敗報告、tests は登録、cmake は構成を担当。
- git ls-files で自前の engine/*/src 以下の C++ ヘッダー、C++・Objective-C++ 実装を集計し、引用符付き include の相対参照切れは0件。83e8e39 時点で VRM と core の animation は各17件。ファイル数のみを理由とする再配置はしていない。

## 変更の対応表

| 領域 | 項目とコミット |
| --- | --- |
| 構成 | BUILD-01 132ff78、MODULE-01 ed225fe、ASSET-BUILD-01 37036ad、DOMAIN-02 721be7f、MODEL-DEPS-01 6f7be7f、TOOLS-01 31be58d、BUILD-02 9e7a957 |
| 実行基盤 | SCRIPT-01 a395354、INPUT-01 12d9182、SHELL-01 9cf50e8、整形 f367966、GRAPH-01 6b6a564、SHELL-02 d5182dc、SHELL-03 c63dae9 |
| モデル | MODEL-01 da17a19、PMX-01 e9ccd32、PMX-TEST-01 a681dce、PMX-02 37ed0e3、VMD-01 49cfca3、VMD-TEST-01 88c38cf、PLAYBACK-01 83e8e39 |
| 描画・物理 | D3D11-VIEW-01 29b5f69、GL-TEST-01 5eeabc7、GL-TEST-02 96b89cc、API-01 d5d2515、PHYSICS-01 936f420、PHYSICS-02 9c221e8 |
| 対象訂正 | WEB-01 53559eb |

EVENT-01（中・COMPLETED、Windows 全体再ビルドと physics_runtime_tests・bone_layer_tests 2/2成功。クリックの除外、ハンドル欠落、キネマティックの除外、Bullet 適用を追加検証）：イベント・ECS の選択と、対象ボーンの剛体に対する物理適用を分離し、クリック時だけフィルターと結果表示を適用。

INPUT-02（中・COMPLETED、MSVC Debug 全体35/35成功、105.47秒。TEMP/enishi-pointer-check でヒット対象外、UI取得時、ドラッグの開始・終了回数、フォーカス喪失、再押下、クリック抑止を確認。非表示ウィンドウでキャプチャ警告があり、OSによる取得成功は未確認。MSVC 解析と抽出ペアの clang-format 検査成功）：SDL3WindowPointer が押下・ドラッグ判定と通知を所有。ウィンドウと入力への参照はイベント処理中のみ借用。

PHYSICS-03（中・COMPLETED、MSVC 再ビルドと physics_runtime_tests・bone_layer_tests 成功、該当翻訳単位の /analyze:only で診断0件）：sleeping_tests の MSVC C6262（22956バイト）に対応。大きな衝突ディスパッチャーを unique_ptr で確保し、ワールドとの破棄順を保持。

## 最終照合（VERIFY-01）

実装の比較範囲は d493077..ee0c72b。対応表の続きは VMD-02 8af3f0f、EVENT-01 0278e2a、INPUT-02 539c579、PHYSICS-03 ee0c72b。個別項目の初期失敗と中間結果は上記に残した。各変更は該当機能の検証後に統合構成で確認した。

- §11 構成・責務。git ls-tree -r --name-only で追跡項目1151→1178、ファイルの直接の親316→322。追加した6か所は src/application/input、engine 下の cmake/shaders、assets_system の pmx/conversion、bypass_shell の protocol、renderer/tests/opengl/support、script/bridge/src/value。既存の親ディレクトリの消滅なし。git diff --shortstat は記録込み107ファイル、1979行追加・1512行削除。engine/*/src の869件で引用符付き相対 include 切れ0。shadow_map_pass_constructor.cpp は従来から別名の shadow_map_render_pass_constructor.h に対応。ファイル名のみの変更は見送った。
- §11 互換性・安全性。既存の公開シグネチャ、C ABI、シェーダー名、端末フレーム形式を維持。入力コールバックの寿命、失敗時の伝播、同時刻キー順、剛体の選択を上記個別検証で確認した。不要な公開リンクを整理し、見かけ上の循環はターゲットを分けて照合した。新規の依存追加なし。
- Windows MSVC 19.52 x64 Debug DirectX。TEMP/enishi-refactor-app-msvc-ninja で cmake --build <dir> --parallel 4、ctest --test-dir <dir> --output-on-failure --no-tests=error -j 2 が35/35成功。最後のテスト専用変更後に --target physics_runtime_tests と -R "physics_runtime_tests|bone_layer_tests" が2/2成功。Ninja のコンパイル引数を用いた cl /analyze:only で変更実装28単位、VMD 再解析3単位、末尾のイベント・入力・テスト5単位を確認（再検査の重複あり）。C6262 は修正後再解析で消失。抽出したイベント物理・SDL ポインター実装とヘッダーに clang-format --dry-run -Werror、全差分に git diff --check 成功。
- WSL GCC 15 Release OpenGL。~/.cache/enishi-refactor-validation/app に cmake -S src -B <dir> -DFETCHCONTENT_UPDATES_DISCONNECTED=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON、cmake --build <dir> --parallel 6 成功。python3 -B .github/scripts/check_test_inventory.py <dir> --scope desktop --backend opengl --config Release で38件確認。LIBGL_ALWAYS_SOFTWARE=1 EGL_PLATFORM=surfaceless ctest --test-dir <dir> --output-on-failure --no-tests=error -E "^(crack_render_tests|opengl_shadow_tests)$" -j 2 が36/36成功（67.88秒）。最終の物理テスト変更を含む。EGL の shadow、skinning、crack 描画成功。
- §11 適用範囲。通常の Linux X11 2件はユーザー指定で CI に委ね、macOS CI は停止指定。push せず、リモート結果は未確認。SDL の実キャプチャと実モデルの目視、全OS・全バックエンドでの操作は保証範囲外。ネイティブの型検証はコンパイラ、Rust は上記 Cargo、Python は実行検証を使用。外部 Musubu の既存警告は残る。変更前の完全な全構成ビルド記録はなく、機能別の前後比較と統合結果を併用した。性能は上記3種の比較に限定し、アプリ全体の起動時間、最大メモリ、生成物サイズの改善は主張しない。
- §11 最終状態。適用項目はすべて COMPLETED、WEB-01 のみユーザー訂正で NOT_APPLICABLE。最新の進展は入力とイベントの分離、テストの警告除去、両環境での回帰確認。停滞0回。実行中の処理・次のローカル実装・許可待ちなし。

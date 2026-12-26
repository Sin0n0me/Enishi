# リファクタリング進捗

開始点は `codex_issue_#45` の `d493077`。実行期限は未設定。開始時からある Musubu の変更、build/docker/.gitkeep の削除、未追跡のファイルは作業対象と分けて扱う。

| ID | 優先度・状態 | 対象・完了条件・証拠 |
| --- | --- | --- |
| BUILD-01 | 高・VERIFYING | DirectX と Vulkan/OpenGL の CMake で重複していたシェーダー一覧を shaders/ShaderNames.cmake に集約。順番は署名の入力なので保持。CI キャッシュキーにも追加。Windows SDK の FXC と Ninja で変更前後に各8本を生成し、ファイル名と SHA256 がすべて一致。ポータブルバンドルの構成・署名比較が残る。 |
| DOMAIN-01 | 高・IN_PROGRESS | src/engine のプロジェクト一覧を取得。各プロジェクトの公開境界、依存方向、混在する機能を調べ、対象ごとに検証して分割する。次は script/bridge の lib.rs の責務とネイティブ ABI を確認する。 |
| WEB-01 | NOT_APPLICABLE（親リポジトリの JS/TS 移行） | git ls-files で js/jsx/ts/tsx/mjs/cjs/mts/cts および html/vue/svelte は0件。script/bridge は外部 Musubu クレートを使うネイティブ staticlib。親リポジトリには移行元の JS/TS モジュールがない。 |
| VERIFY-01 | 高・PENDING | ビルド、適用対象のテスト・静的解析の基準と変更後の結果を比較する。Windows の Python 実行エイリアスは起動できず、Windows の py ランチャーも既定の Python を検出できなかった。今回の CI inventory は未実行。全体照合は各ドメインの監査後。 |

BUILD-01 の比較には一時ディレクトリの言語非依存 CMake プロジェクトから enishi_compile_hlsl_shaders を呼び出し、前後の別ディレクトリで `cmake --build <dir> --target shaders` を実行した。実行ファイル・モデル表示の検証はこの比較に含まれない。

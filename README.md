# VEER

「回避を駆使して戦う」をコンセプトとした3Dアクションゲームです。

回避・攻撃時の爽快感、ボスの自然な挙動や存在感、
制作を支える各種エディタを重視して制作しています。

<br>

| 項目 | 内容 |
|---|---|
| 制作人数 | 1人 |
| 制作開始 | 2026年4月～現在 |
| 使用言語 | C++23 / HLSL / Lua |
| グラフィックスAPI | DirectX 11 |
| 開発環境 | Visual Studio 2022 |

<br>

<h2 align="center">
  <a href="https://github.com/iiiiiinnnnnnnn/VVV/releases/download/Release/Development.zip">
    ≪ 最新版ダウンロード ≫
  </a>
</h2>

<br>

<table align="center">
  <tr>
    <td><img src="Publishes/Screenshot1.png" width="400"></td>
    <td><img src="Publishes/Screenshot2.png" width="400"></td>
  </tr>
  <tr>
    <td><img src="Publishes/Screenshot3.png" width="400"></td>
    <td><img src="Publishes/Screenshot4.png" width="400"></td>
  </tr>
</table>

## 操作方法

| 操作 | キーボード・マウス | コントローラー（Xbox） |
|---|---|---|
| 移動 | WASD | 左スティック |
| カメラ操作 | マウス移動 | 右スティック |
| 攻撃 | 左クリック | B / RT |
| 回避 | Space | A / LT |
| ダッシュ | 左Shift | 左スティック押し込み |
| しゃがみ | Ctrl | 右スティック押し込み |
| カメラ方向の補正 | 右クリック | LB / RB |
| ポーズ | Esc | Menu |

## 使用ライブラリ

| ライブラリ | 用途 |
|---|---|
| DirectXTK | DirectX開発支援 |
| DirectXTex | テクスチャ処理 |
| NVIDIA PhysX | 物理演算 |
| Recast & Detour | NavMesh生成・経路探索 |
| Effekseer | エフェクト |
| Dear ImGui | エディタ・デバッグUI |
| Lua | スクリプトによる行動制御 |
| sol2 | C++とLuaの連携 |

## ディレクトリ構成

| ディレクトリ | 内容 |
|---|---|
| [Source/Animation](Source/Animation) | アニメーション・IK |
| [Source/Application](Source/Application) | アプリケーション・設定管理 |
| [Source/Audio](Source/Audio) | サウンド |
| [Source/Core](Source/Core) | 基盤システム |
| [Source/Gameplay](Source/Gameplay) | ゲームロジック・AI・シーン管理 |
| [Source/Physics](Source/Physics) | 物理演算・ナビゲーション |
| [Source/Rendering](Source/Rendering) | 描画システム |
| [Source/Resource](Source/Resource) | リソース管理 |
| [Source/UI](Source/UI) | UI |
| [Shader](Shader) | HLSLシェーダー |
| [Resources](Resources) | ゲームリソース |
| [Tools](Tools) | 開発支援ツール |
| [External](External) | 外部ライブラリ |

## ビルド方法

1. リポジトリをクローンする。
2. `VEER.sln` をVisual Studioで開く。
3. ソリューション構成を `Development`、プラットフォームを `x64` に設定する。
4. ソリューションをビルドする。

## ビルド環境

- Windows 11 (64-bit)
- Visual Studio 2022
- MSVC v143
- Windows SDK
- DirectX 11対応GPU

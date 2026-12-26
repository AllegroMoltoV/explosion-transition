# 爆発オチトランジション / Explosion Transition

[![a11v lab](https://a11v.dev/badge.svg)](https://a11v.dev/explosion-transition)

OBS Studio でシーンを切り替えると、画面中央の爆発が映像全体を覆い、次のシーンが浮かび上がります。演出は爆発音を含めて 3 秒固定です。音割れを演出した効果音が鳴るため、初回は小さな音量で試してください。

![OBSでアバターが爆炎に包まれ、桜の背景に切り替わる様子](.soko-kun/image.gif)

[アバターが爆発音とともに消え、桜の背景に切り替わる様子を YouTube で見る](https://youtu.be/EvB2Nemkbg8)

[配信プラグイン倉庫くん](https://soko-kun.a11v.dev/plugins/allegromoltov/explosion-transition) / [Plugin Soko-kun](https://soko-kun.a11v.dev/plugins/allegromoltov/explosion-transition?lang=en)

## Windows 版の導入

Windows x64 の OBS Studio 33.0.1 で動作を確認しました。効果音の再生には標準のメディアソースを使います。

1. OBS Studio を終了し、[最新版の ZIP](https://github.com/AllegroMoltoV/explosion-transition/releases/latest/download/explosion-transition-windows-x64.zip) を展開します。
2. `explosion-transition` フォルダーを `%ProgramData%\obs-studio\plugins\` にコピーします。ポータブル版の場合は OBS のルート直下にある `plugins` にコピーします。
3. `explosion-transition` の直下に `explosion-transition.dll` と `data` が並ぶことを確認します。
4. OBS Studio の「シーントランジション」で「＋」を押し、「爆発オチトランジション」を追加します。
5. 2 つのシーンを切り替えて録画し、映像と音量を確認します。

## 設定

| [項目](docs/terms.md) | 初期値 | 動作 |
| --- | --- | --- |
| 切り替え前の画面を揺らす | オン | 爆発直後に元のシーンだけを短く揺らします。 |
| 爆発音の音量 | 100% | 0% で爆発音だけを消します。50% で振幅が半分になります。 |
| 爆発音のモニタリング | モニターオフ | 手元で聞く音と配信・録画に送る音を選びます。 |

| 設定 | 手元のモニター音とプレビュー | 通常の切り替え時に配信・録画へ直接送る音 |
| --- | --- | --- |
| モニターオフ | なし | あり |
| モニターのみ（出力ミュート） | あり | なし |
| モニターと出力 | あり | あり |

プレビューで爆発音を聞くには「モニターのみ（出力ミュート）」または「モニターと出力」を選びます。音量を 0% にすると両方の経路で消音します。

デスクトップ音声でモニター音を取り込むと、プレビューや「モニターのみ」の音も配信・録画に入ります。二重再生や意図しない配信を防ぐには、取り込み対象外の機器を OBS のモニタリングデバイスに指定してください。

元のシーンと次のシーンの音声をクロスフェードします。爆発音とほかの音が重なると合計音量が上がるため、録画時の音量に合わせて調整してください。

爆発を表示できない場合は、ZIP に含まれる `data` フォルダー全体を入れ直してください。削除する場合は OBS Studio を終了し、導入した `explosion-transition` フォルダーだけを取り除きます。

## ライセンスと素材

プラグイン本体は [GNU GPL v2](LICENSE) で配布します。爆炎は [Unity Labs の Explosion02HD](https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks)、効果音は Freesound の [Evan Cruder](https://freesound.org/people/Evan%20Cruder/sounds/160797/)、[modusmogulus](https://freesound.org/people/modusmogulus/sounds/784163/)、[SamsterBirdies](https://freesound.org/people/SamsterBirdies/sounds/592000/) の CC0 1.0 素材を加工しました。[素材と加工内容](THIRD_PARTY_NOTICES.md) に出典を記載しています。プラグイン自体に外部通信や有料機能はありません。

## English

Explosion Transition covers the screen with a fireball and fades into the next scene over three seconds. Close OBS Studio 33 on Windows x64, extract the release ZIP and copy the entire `explosion-transition` folder into `%ProgramData%\obs-studio\plugins` or the portable installation's `plugins` directory. Add Explosion Transition under Scene Transitions. Disable shake or lower the intentionally distorted explosion sound as needed. At zero volume only the scene audio remains. Monitoring defaults to Monitor Off. Select Monitor Only to mute direct output or Monitor and Output to keep it. Both enable preview sound. Use a monitoring device excluded from desktop capture to avoid sending preview or duplicate audio to the stream. Make a short test recording before streaming.

## 変更履歴

- 1.0.0 初版。画面揺れ、爆発音の音量とモニタリングを設定できます。

---

<img src="https://raw.githubusercontent.com/AllegroMoltoV/a11v-dev/main/site/assets/logo-on-light.svg#gh-light-mode-only" alt="a11v lab" width="120"><img src="https://raw.githubusercontent.com/AllegroMoltoV/a11v-dev/main/site/assets/logo-on-dark.svg#gh-dark-mode-only" alt="a11v lab" width="120">

by [a11v lab](https://a11v.dev/explosion-transition).

a11v lab のロゴは、このリポジトリのライセンスの対象外です。 / The a11v lab logo is not covered by this repository's license.

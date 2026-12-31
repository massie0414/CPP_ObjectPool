# オブジェクトプールのサンプル

![オブジェクトプール](docs/objectpool-eyecatch.png)

ゲームで使うオブジェクトプールの動きを、画面で確認できるC++のサンプルプログラムです。シューティングゲームの弾を撃つと、128発分のプールのどの枠が使われ、いつ回収されたかがリアルタイムに分かります。

解説記事: [ゲームプログラミングにおけるオブジェクトプール｜C++で弾を再利用する](https://massie0414.com/index.php/game_production/game-programming/17942/)

![3方向弾を撃っている画面](docs/screenshot-threeway.png)

実行中の動画: [docs/objectpool-sample-demo.mp4](docs/objectpool-sample-demo.mp4)（約29秒、音声なし）

## 必要な環境

- Windows 10 / 11 (x64)
- Visual Studio 2026（「C++ によるデスクトップ開発」ワークロード、ツールセット v145）

描画にはWindows標準のWin32 APIとGDI+を使っているため、外部ライブラリは不要です。

## 実行方法

1. `ObjectPoolSample.sln` をVisual Studio 2026で開く
2. F5キーで実行する

## 操作

| 操作 | 動作 |
|---|---|
| ← / → | 移動 |
| Space | 発射（押し続けると連射） |
| 1 | 通常弾 |
| 2 | 3方向弾 |
| 3 | 全方位弾（撃ち続けるとプールが満杯になる） |
| S | スロー（1/4の速さ）の切り替え |
| P | 一時停止 / 再開 |
| R | 最初から |
| Esc | 終了 |

## 画面の見方

- 弾に書かれた数字は、その弾が使っているプールの枠の番号です。
- 右側の128個の枠がプールです。黄色は使用中で、下の青い線は残りの寿命です。
- 回収された枠は、理由に応じた色で光ってから空きに戻ります。赤は命中、緑は画面外、紫は寿命切れです。
- 白い枠は、次の発射で使う空きです。
- 枠の中の「3回」などは、その枠を使った回数です。2回以上なら、同じ領域が再利用されています。
- 「発射のたびに new する場合」の回数は、発射した弾の数から求めた値です。実際に `new` は呼んでいません。

## プールの処理

`BulletPool.h` の `SpawnBullet` は、空きを先頭から探して弾を発射します。`Bullet` 全体を代入するので、前回の発射で変わった値は残りません。

```cpp
bool SpawnBullet(float x, float y, float vx, float vy)
{
    const std::size_t index = FindFree();
    if (index == kCapacity)
    {
        return false; // 全弾が使用中なので、今回は発射しない
    }

    // 全体を代入して、前回の発射で変わった値を残さない
    m_bullets[index] = Bullet{ true, x, y, vx, vy, kLifeTime };
    if (onSpawn)
    {
        onSpawn(index);
    }
    return true;
}
```

回収は `Recycle` にまとめています。`active` を `false` にするだけで、領域は解放しません。

| 回収する理由 | 判定する場所 |
|---|---|
| 寿命切れ（2秒） | `BulletPool.h` の `UpdateBullets` |
| 命中、画面外 | `Game.h` の `RecycleFinishedBullets` |

`onSpawn` と `onRecycle` は画面に表示するための通知で、プールの動作には必要ありません。

## プールが満杯のとき

全方位弾は遅い弾を大量に撃つため、128発では足りなくなります。空きがなければ `SpawnBullet` は `false` を返し、このサンプルでは発射をあきらめて数だけ記録します。

![プールが満杯になった画面](docs/screenshot-full.png)

撃つのをやめると弾はすべて回収され、次の発射では先頭の枠から再び使われます。

![同じ枠を再利用している画面](docs/screenshot-reuse.png)

## ファイル構成

| ファイル | 内容 |
|---|---|
| `ObjectPoolSample.sln` | ソリューション |
| `ObjectPoolSample/BulletPool.h` | 弾のオブジェクトプール |
| `ObjectPoolSample/Game.h` | 自機、敵、当たり判定など、弾を撃つ側の処理 |
| `ObjectPoolSample/main.cpp` | ウィンドウ、操作、描画の処理 |
| `docs/` | スクリーンショット、実行中の動画、アイキャッチ画像 |

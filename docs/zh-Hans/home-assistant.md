<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant 与 Boréale 代理

PlayShelf 可以告诉 [Home Assistant](https://www.home-assistant.io/) 它在做什么：剩余的下载、正在进行的下载、SD 卡的剩余空间。它通过 **Boréale 代理**来实现，这是一个在主机后台运行的小程序，为所有 Boréale 自制软件（目前是 PlayGuard 和 PlayShelf）保持与你的 MQTT broker 的同一个连接。每个自制软件把自己的信息和指令加进去；代理则自行发布主机本身的信息。

你需要一个 MQTT broker（Home Assistant 的 Mosquitto 加载项就可以）、Home Assistant 中的 [Boréale 集成](https://github.com/boreale-labs/boreale-ha)，以及主机上的 Atmosphère（代理是一个 sysmodule）。

## 在 Home Assistant 中会出现什么

- **仅由代理提供**，没有打开任何自制软件时：主机的硬件、电源、网络和存储、它是否在线以及上次出现的时间，以及 Boréale 自制软件的通知。
- **有 PlayShelf 时**：*PlayShelf 剩余下载*、*PlayShelf 下载进度*、*PlayShelf 最近安装*、*PlayShelf SD 卡剩余空间*、*PlayShelf 正在下载*和 *PlayShelf 下载问题*，以及按钮*暂停 PlayShelf 下载*。它们在 PlayShelf 打开时出现，在它关闭时变为不可用。这个按钮会暂停队列；要继续，请在主机上操作。
- **有 PlayGuard 时**：家长控制、游戏时间、游戏，以及来自 Home Assistant 的指令，详见它自己的文档。

## 从 PlayShelf 中设置

1. **偏好设置 › Home Assistant 连接**：开启*连接到 broker*，并填写 broker 的地址和端口；如果它使用安全连接，则开启*安全连接 (TLS)*；再填写它要求的用户名和密码。这些设置是共享的：PlayGuard 和代理读取同一个文件（`sd:/config/boreale/link.conf`），所以只需设置一次。
2. **偏好设置 › Boréale 代理**：选择**安装**。PlayShelf 自带一份代理的副本，把它放到 SD 卡上，启动它并检查它是否应答；如果新的没有应答，就会放回之前的那个。**随主机启动**会让它在重启后继续运行。
3. 在 Home Assistant 中添加 Boréale 集成：它会自己在 broker 上找到这台主机。

之后，同一个画面还会提供：PlayShelf 自带了更新的代理时的**更新**、**立即停止**或**立即启动**，以及**移除**。停止或更新会让代理干净地离开 broker，所以 Home Assistant 会看到主机下线，而不是等待超时。

## 发布 PlayShelf 的状态

*偏好设置 › 发布 PlayShelf 的状态（Boréale 代理）*决定 PlayShelf 是否与代理通信。关闭时，它保持沉默：没有下载、没有剩余空间、没有按钮，它的实体会变为不可用。代理和其他自制软件不受影响。

## 须知

- 代理和 PlayShelf 发布的内容只会发到*你的* broker。
- broker 的密码以明文保存在 SD 卡的 `link.conf` 中，与其他自制软件的设置一样。请使用只能访问这台主机主题（topic）的用户，并在 broker 允许时使用 TLS。
- 代理由 PlayShelf 或 PlayGuard 安装，谁先用就由谁安装；两者管理的是同一个代理。

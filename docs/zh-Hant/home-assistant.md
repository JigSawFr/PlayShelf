<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant 與 Boréale 代理程式

PlayShelf 可以告訴 [Home Assistant](https://www.home-assistant.io/) 它正在做什麼：剩餘的下載、進行中的下載、SD 卡的剩餘空間。它透過 **Boréale 代理程式**來做到，這是一個在主機背景執行的小程式，為每個 Boréale 自製軟體（目前是 PlayGuard 和 PlayShelf）維持一條連到你的 MQTT broker 的連線。每個自製軟體都為它加入自己的資訊和指令；代理程式則自己發布主機本身的資訊。

你需要一個 MQTT broker（Home Assistant 的 Mosquitto 附加元件即可）、Home Assistant 中的 [Boréale 整合](https://github.com/boreale-labs/boreale-ha)，以及主機上的 Atmosphère（代理程式是一個 sysmodule）。

## 在 Home Assistant 中會出現什麼

- **單靠代理程式**，不需要開啟任何自製軟體：主機的硬體、電源、網路和儲存空間、是否在線以及上次被看到的時間，還有 Boréale 自製軟體的通知。
- **搭配 PlayShelf**：*PlayShelf 剩餘下載數*、*PlayShelf 下載進度*、*PlayShelf 上次安裝*、*PlayShelf SD 卡剩餘空間*、*PlayShelf 下載中*和*PlayShelf 下載問題*，以及按鈕*暫停 PlayShelf 下載*。它們在 PlayShelf 開啟時出現，關閉時變成無法使用。這個按鈕會暫停佇列；要繼續，請在主機上操作。
- **搭配 PlayGuard**：家長監護、遊玩時間、遊戲，以及來自 Home Assistant 的指令，如它自己的文件所述。

## 從 PlayShelf 設定

1. **偏好設定 › Home Assistant 連結**：開啟*連線到 broker*，並填入 broker 的位址和連接埠；如果它使用*安全連線 (TLS)*，也要開啟，再填入它要求的使用者名稱和密碼。這些設定是共用的：PlayGuard 和代理程式讀取同一個檔案（`sd:/config/boreale/link.conf`），所以只需設定一次。
2. **偏好設定 › Boréale 代理程式**：選擇**安裝**。PlayShelf 附帶一份代理程式，會把它放到 SD 卡上、啟動它，並檢查它是否有回應；如果新的沒有回應，會放回先前的。**隨主機啟動**會讓它在重新啟動後繼續執行。
3. 在 Home Assistant 中新增 Boréale 整合：它會自己在 broker 上找到主機。

同一個畫面之後會在 PlayShelf 附帶更新的代理程式時提供**更新**，以及**立即停止**或**立即啟動**，和**移除**。停止或更新會讓代理程式乾淨地離開 broker，因此 Home Assistant 會看到主機離線，而不是等到逾時。

## 發布 PlayShelf 的狀態

*偏好設定 › 發布 PlayShelf 的狀態（Boréale 代理程式）*決定 PlayShelf 是否與代理程式交談。關閉時，它保持沉默：沒有下載、沒有剩餘空間、沒有按鈕，它的實體會變成無法使用。代理程式和其他自製軟體不受影響。

## 須知

- 代理程式和 PlayShelf 發布的內容，只會送到*你的* broker。
- broker 的密碼以純文字保存在 SD 卡上的 `link.conf` 中，和其他自製軟體的設定一樣。請使用只能存取這台主機主題的使用者，並在 broker 允許時使用 TLS。
- 代理程式由 PlayShelf 或 PlayGuard 安裝，看你先使用哪一個；兩者管理的是同一個。

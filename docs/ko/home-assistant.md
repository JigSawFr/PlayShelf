<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant와 Boréale 에이전트

PlayShelf는 남은 다운로드, 진행 중인 다운로드, SD 카드의 남은 공간 등 자신이 하고 있는 일을 [Home Assistant](https://www.home-assistant.io/)에 알릴 수 있습니다. **Boréale 에이전트**를 통해 알리는데, 이는 본체에서 백그라운드로 실행되며 모든 Boréale 홈브루(현재는 PlayGuard와 PlayShelf)를 위해 MQTT 브로커에 연결 하나를 유지하는 작은 프로그램입니다. 각 홈브루는 자신의 정보와 명령을 여기에 추가하고, 에이전트는 본체 자체의 정보를 스스로 게시합니다.

MQTT 브로커(Home Assistant의 Mosquitto 애드온이면 됩니다), Home Assistant의 [Boréale 통합](https://github.com/boreale-labs/boreale-ha), 그리고 본체의 Atmosphère가 필요합니다(에이전트는 sysmodule입니다).

## Home Assistant에 나타나는 것

- **에이전트만으로**, 열려 있는 홈브루가 없어도: 본체의 하드웨어, 전원, 네트워크, 저장 공간, 온라인인지 여부와 마지막으로 확인된 시각, 그리고 Boréale 홈브루의 알림.
- **PlayShelf와 함께**: *PlayShelf 남은 다운로드*, *PlayShelf 다운로드 진행률*, *PlayShelf 마지막 설치*, *PlayShelf SD 카드 여유 공간*, *PlayShelf 다운로드 중*, *PlayShelf 다운로드 문제*, 그리고 버튼 *PlayShelf 다운로드 일시 정지*. PlayShelf가 열려 있는 동안 나타나고 닫히면 사용 불가가 됩니다. 버튼은 대기열을 일시 정지하며, 재개하려면 본체에서 하세요.
- **PlayGuard와 함께**: 자녀 보호 기능, 플레이 시간, 게임, 그리고 Home Assistant의 명령. 자체 문서에 나와 있는 대로입니다.

## PlayShelf에서 설정하기

1. **환경 설정 › Home Assistant 연결**: *브로커에 연결*을 켜고 브로커의 주소와 포트, 사용한다면 *보안 연결(TLS)*, 브로커가 요구하는 사용자와 비밀번호를 입력합니다. 이 설정은 공유됩니다. PlayGuard와 에이전트가 같은 파일(`sd:/config/boreale/link.conf`)을 읽으므로 한 번만 설정하면 됩니다.
2. **환경 설정 › Boréale 에이전트**: **설치**를 고릅니다. PlayShelf가 에이전트 사본을 가지고 있다가 SD 카드에 넣고, 시작하고, 응답하는지 확인합니다. 새 에이전트가 응답하지 않으면 이전 것이 복구됩니다. **본체와 함께 시작**은 재시작 뒤에도 계속 실행되게 합니다.
3. Home Assistant에서 Boréale 통합을 추가합니다. 브로커에서 본체를 스스로 찾습니다.

같은 화면은 이후 PlayShelf에 더 새로운 에이전트가 있을 때 **업데이트**, 그리고 **지금 중지** 또는 **지금 시작**, **제거**를 제공합니다. 중지하거나 업데이트하면 에이전트가 브로커에서 깔끔하게 나가므로, Home Assistant는 시간 초과를 기다리지 않고 본체가 오프라인이 된 것을 바로 알게 됩니다.

## PlayShelf의 상태 게시

*환경 설정 › Publish PlayShelf's state (Boréale agent)*는 PlayShelf가 에이전트와 아예 통신할지를 정합니다. 끄면 PlayShelf는 아무것도 보내지 않습니다. 다운로드도, 여유 공간도, 버튼도 없으며 그 엔티티는 사용 불가가 됩니다. 에이전트와 다른 홈브루는 영향을 받지 않습니다.

## 알아 두면 좋은 것

- 에이전트와 PlayShelf가 게시하는 것은 *내* 브로커로만 갑니다.
- 브로커의 비밀번호는 다른 홈브루의 설정과 마찬가지로 SD 카드의 `link.conf`에 평문으로 보관됩니다. 이 본체의 토픽에만 접근할 수 있는 사용자를 쓰고, 브로커가 허용하면 TLS를 쓰세요.
- 에이전트는 PlayShelf나 PlayGuard 중 먼저 쓰는 쪽이 설치하며, 둘 다 같은 에이전트를 관리합니다.

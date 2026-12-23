# Seoul Delivery · 서울

[English](README.md) · **한국어**

Seoul Delivery는 실제 도로와 건물 데이터를 바탕으로 서울 25개 자치구를 구현한 3D 도시입니다. 직접 운전하거나 게임을 만들고, 같은 경로에서 AI 에이전트의 주행 성능을 비교할 수 있습니다.

**[브라우저에서 플레이](https://seoul-delivery-web.vercel.app/)** · [4K 영상 다운로드](https://github.com/imbibekk/seoul-delivery/releases/download/seoul-in-game-4k/Seoul-Modern-60s-4K.mp4) · [설치 방법](#시작하기) · [기여하기](#기여하기)

| [웹 버전 플레이](https://seoul-delivery-web.vercel.app/) | [서울을 달리다 · 4K 영상](https://github.com/imbibekk/seoul-delivery/releases/tag/seoul-in-game-4k) |
| --- | --- |
| <a href="https://seoul-delivery-web.vercel.app/"><img src="docs/images/browser-gwanghwamun.jpg" width="480" alt="광화문 앞 도로를 달리는 웹 버전 화면"></a> | <a href="https://github.com/imbibekk/seoul-delivery/releases/tag/seoul-in-game-4k"><img src="docs/images/seoul-in-game.jpg" width="480" alt="남산과 N서울타워가 보이는 영상 표지"></a> |
| 별도 설치 없이 광화문에서 출발합니다. | 언리얼 엔진 버전에서 촬영한 60초 영상입니다. MP4, 177MB. |

## 첫 주행

처음 접속할 때 **한국어** 또는 **English**를 선택하세요. 주행 중에도 화면 상단에서 언어를 바꿀 수 있습니다.

1. **경로 → AI 주행**를 선택하면 광화문에서 연세대학교 정문까지 4.35km를 자동으로 주행합니다. 방향키나 브레이크를 누르면 직접 운전할 수 있습니다.
2. **서울 생활** 또는 **V**를 눌러 도로별 통행속도와 교차로 신호를 확인하세요. **버스**에서 자치구와 노선을 고르면 최근 버스 위치를 미니맵에 표시할 수 있습니다.
3. **서울 지도**에서 익숙한 동네를 찾아보세요. 실제와 다른 길이나 건물이 보이면 [위치와 이동 방향을 알려 주세요](https://github.com/imbibekk/seoul-delivery/issues/new).

[웹 버전 조작법과 개발 가이드](Web/README.md) · [에이전트 실행하기](#에이전트-실행하기)

## 데이터와 검증

서울특별시, 서울교통공사, OpenStreetMap의 자료를 바탕으로 도로, 건물 윤곽, 횡단보도, 대중교통 노선을 구현했습니다. 일부 건물의 높이와 외관은 추정한 값입니다. 일부 주행 경로는 [카카오맵과 대조해 확인합니다](Seoul/ROUTE_REVIEW.md).

게임 속 차량은 시뮬레이션으로 움직입니다. 웹 버전은 도로 구간과 진행 방향이 일치할 때 최신 통행속도를 반영하고, 교차로 위치와 방향을 확인한 경우에만 실제 신호를 적용합니다. 관측값이 없거나 오래되면 가능한 구간에서 과거 통계를 사용하고 신호는 시뮬레이션으로 전환합니다.

| 웹 버전 검사 | 결과 |
| --- | --- |
| [전체 경로](docs/checks/routes.csv) | 출발지 26곳과 목적지 11곳을 조합한 **286개 경로를 모두 완주**했습니다. 총 3,804km를 주행했고 기록된 충돌은 0건입니다. |
| [실시간 정보](docs/checks/districts.csv) | 25개 자치구에서 각각 도로 통행속도, 버스 위치, 교차로 신호 표본을 확인했습니다. 지역과 시점에 따라 수신 여부가 달라집니다. |
| [추가 주행](docs/checks/regressions.csv) | 출근 시간대와 주말 조건에서 7회, 저장한 실측 통행속도를 적용해 5회 주행했습니다. |

전체 경로 검사는 평일 오후 6시 교통 패턴으로 조건을 고정했습니다. 보행자와 실시간 정보 갱신은 제외했습니다. 게임에서 완주한 경로도 실제 도로의 회전 제한이나 차로 배치와 다를 수 있습니다.

[검증한 버전](https://github.com/imbibekk/seoul-delivery/commit/67928bbc6638a9732e117f3f7b7774c4aad16c89) · [검사 재현 방법](Web/README.md#reproduce-the-full-traffic-check) · [데이터 출처와 적용 범위](Web/DATA.md)

## 언리얼 엔진 버전

<p>
  <img src="docs/images/namsan.jpg" width="49%" alt="게임에서 바라본 남산 숲과 N서울타워">
  <img src="docs/images/line-2.jpg" width="49%" alt="게임 속 한강 철교를 건너는 초록색 지하철 2호선 전동차">
</p>

언리얼 엔진 5.7로 구현한 서울은 오프라인에서 실행됩니다. **서울 25개 자치구를 762개 지도 타일**로 나누고, 이동할 때 주변 타일을 불러옵니다.

| 분야 | 체험할 수 있는 기능 |
| --- | --- |
| [도로와 명소](Seoul/Visitor%20drives.md) | 출발지 26곳과 목적지 11곳 중에서 경로를 고르세요. 일방통행로와 터널을 지날 때 가는 길과 돌아오는 길이 어떻게 달라지는지 비교할 수 있습니다. |
| [동네 탐방](Seoul/Neighborhoods.md) | 서울 시내 건물 70만 동 이상의 평면 윤곽을 반영한 425개 행정동을 걸어서 둘러볼 수 있습니다. |
| [대중교통](Seoul/Field.md) | 정류장을 찾고, 지도에 표시된 버스 노선을 따라가거나, 시간표를 바탕으로 지하철 이동 경로를 짤 수 있습니다. |
| [게임](Seoul/Rider.md) | 자치구마다 한 곳씩 지정된 카페를 오가며 스쿠터로 배달하거나 홍대 거리를 걸어 보세요. |
| [에이전트 도구](Seoul/Tools/seoul_agent.py) | Python이나 MCP 클라이언트에서 장소와 주변 교통 상황을 조회하고, 경로를 계획하고, 주행 상황을 확인할 수 있습니다. |

## 시작하기

저장소를 복제하기 전에 Git LFS를 설치하세요. 저장소에는 가공된 도시 데이터와 원본 에셋이 들어 있습니다. 엔진과 빌드된 게임 실행 파일은 별도입니다.

```sh
git lfs install
git clone https://github.com/imbibekk/seoul-delivery.git
cd seoul-delivery
git lfs pull
```

### 웹 버전 실행하기

Node.js 24에서 아래 명령을 실행한 뒤 터미널에 표시된 주소를 여세요. 기본 개발 서버는 API 키 없이 과거 교통 통계로 실행됩니다. [실시간 정보 연결과 에이전트 실험](Web/README.md)

```sh
(cd Web && npm ci && npm run dev)
```

<details>
<summary>Python으로 장소 검색과 보행로 검사하기</summary>

Python 3.11 이상에서 광화문을 검색하고 에이전트 도구 목록을 확인해 보세요. 마지막 명령은 서울 25개 자치구의 보행 경로와 횡단보도 데이터를 검사합니다.

```sh
bash Seoul/Agent.command search 광화문
bash Seoul/Agent.command tools
bash Seoul/VerifyFootways.command --data-only
```

[경로 탐색 보고서](Seoul/Reference/Pilot/Junctions/README.md)를 재현하려면 C++20을 지원하는 Clang과 zlib를 설치한 뒤 `bash Seoul/Tests/check_routes.sh`를 실행하세요. 이 검사는 경로 탐색 결과를 비교합니다. 차량이 실제로 어떻게 움직이는지는 게임 안에서 주행 테스트로 확인합니다.

</details>

<details>
<summary>macOS에서 언리얼 엔진 버전 빌드하기</summary>

Xcode와 언리얼 엔진 5.7을 설치하고 저장소 최상위 폴더에서 원하는 명령을 실행하세요.

```sh
bash Seoul/Prepare.command    # 에디터에서 서울 지도 열기
bash Seoul/BuildMac.command   # 개발용 앱 패키징 및 검증
```

두 스크립트 모두 첫 번째 인수로 엔진 설치 경로를 받습니다. 기본 경로는 `/Users/Shared/Epic Games/UE_5.7`입니다. 빌드가 끝나면 `Seoul-Builds/` 아래에 생성된 `Seoul.app`의 경로가 표시됩니다.

앱을 열고 **F8**로 경로를 선택하세요. 경로 메뉴에서 **R**을 누르면 출발지와 목적지가 바뀌고 **Enter**를 누르면 주행을 시작합니다. **WASD** 또는 방향키로 운전하고 **Space**로 제동합니다. **V**는 시점 전환, **M**은 지도, **L**은 조작법 안내입니다.

</details>

## 에이전트 실행하기

웹 버전에서 [브라우저 콘솔로 주행 실험](Web/README.md#run-a-driving-experiment)을 시작할 수 있습니다. 아래는 macOS에서 실행하는 언리얼 엔진 버전의 예시입니다.

<p>
  <img src="docs/images/gangnam.jpg" width="49%" alt="강남에서 주행하는 에이전트와 주행 중 기록한 속도 및 가속 페달 입력값">
  <img src="docs/images/teheran-ro.jpg" width="49%" alt="게임에서 비가 내리는 테헤란로를 달리는 차량">
</p>

에이전트가 **광화문에서 연세대학교 정문까지** 운전하는 모습을 확인해 보세요. 아래 경로를 Mac 빌드가 끝날 때 표시된 앱 경로로 바꿔 주세요.

```sh
export SEOUL_APP="/absolute/path/to/Seoul.app"
bash Seoul/Agent.command --app "$SEOUL_APP" drive start-palace start-yonsei
```

주행 중에는 속도와 남은 거리, 신호등 상태가 표시됩니다. 모델 컨텍스트 프로토콜(MCP) 클라이언트에 연결하려면 저장소 최상위 폴더에서 `bash Seoul/Agent.command --app "$SEOUL_APP" serve`를 표준 입출력(stdio) 방식으로 실행하도록 설정하세요.

`coverage` 명령을 사용하려면 별도의 주행 기록 파일인 `Seoul/Reference/Pilot/Drives.csv`가 필요합니다. 이 파일은 저장소에 포함되어 있지 않습니다.

<details>
<summary>추가 주행 명령과 검사 방법</summary>

`SEOUL_APP`을 설정한 뒤 `bash Seoul/Field.command visitors`를 실행하면 경로 메뉴가 열립니다. `visitors` 대신 `yonsei`, `return`, `sajik-gate`를 입력하면 [해당 경로](Seoul/Connections.md)에서 출발합니다. `flyover`를 선택하면 현저고가차도 출구 부근에서 주행을 재개합니다. 그래픽 품질을 높이려면 `SEOUL_FULL_DETAIL=1 bash Seoul/Field.command flyover`를 실행하세요.

GPS 경로를 따라가다가 정차한 상태에서 **Shift+R**을 누르면 목적지를 유지한 채 차량 뒤쪽에서 다시 출발할 수 있는 빈자리를 찾습니다. **R**만 누르면 주행을 초기화합니다.

**Shift+M**으로 교통 메뉴를 열고 **J**로 교차로, **B**로 버스, **H**로 한강버스 겨울철 운항 시간표를 확인하세요. [아침 출근길](Seoul/Commute.md), [도시 전경과 한강 주행 코스](Seoul/Skyline.md), [조명과 날씨](Seoul/Lighting.md), [Mac 실행 도구](Seoul/MacLaunchers)도 참고하세요. NumPy와 Pillow를 설치한 뒤 `python3 Seoul/Tests/light.py`를 실행하면 지도 타일 경계에서 조명이 자연스럽게 이어지는지 검사합니다.

</details>

## 기여하기

**익숙한 거리가 실제와 다른가요?** 게임을 설치하지 않아도 [GitHub 이슈로 제보](https://github.com/imbibekk/seoul-delivery/issues/new)할 수 있습니다. 가까운 건물이나 좌표, 이동 방향, 실제와 다른 점을 한국어나 영어로 적어 주세요. 지도 링크나 스크린샷을 첨부해 주시면 위치를 찾기 쉽습니다.

| 관심 분야 | 처음 해 볼 만한 작업 |
| --- | --- |
| 지역 정보·공간정보(GIS) | [검토가 필요한 교차로](Seoul/Reference/Pilot/Junctions/Deck%20review.csv) 한 곳을 골라 난간이 회전을 가로막는지, 두 도로가 서로 다른 높이로 지나가는지 확인해 주세요. 진입로와 진출로의 ID도 함께 적어 주세요. |
| 3D 모델링·건축 | 가게 외관, 지하철역 출입구, 주요 건축물 중 한 곳을 개선해 보세요. 같은 시점에서 찍은 수정 전후 화면과 참고 자료의 출처를 공유해 주세요. |
| TypeScript·Three.js | [경로 ID](docs/checks/routes.csv)로 교통 문제를 재현하고 [Web/tests](Web/tests)에 테스트를 추가해 주세요. |
| AI·로봇공학 | 반복해서 실행할 수 있는 주행 과제를 설계해 보세요. 출발지, 목적지, 교통 상황과 함께 실패 여부를 판단할 수 있는 측정 기준을 정해 주세요. |
| C++·언리얼 엔진 | [보행로 문제](Seoul/Footways.md)나 [주행 경로 문제](Seoul/Reference/Pilot/Junctions/README.md)를 재현하고 수정해 보세요. 같은 문제가 다시 발생하면 감지할 수 있도록 회귀 테스트도 추가해 주세요. |

**변경 사항을 제출하는 방법**

1. 저장소를 포크하고 새 브랜치를 만드세요. 한 번에 한 장소나 한 가지 동작에 집중해 주세요.
2. 데이터나 에셋을 추가할 때는 출처, 날짜, 라이선스, 가공 과정을 기록해 주세요. 재배포할 수 있는 자료만 포함하고 API 키와 개인정보는 제외해 주세요.
3. `main` 브랜치로 풀 리퀘스트(PR)를 보내 주세요. 대상 위치나 시나리오, 변경 내용, 테스트 방법을 함께 적어 주세요.

## 소스 코드와 자료 출처

[웹 소스 코드](Web/src) · [웹 버전 자료 출처](Web/ATTRIBUTION.md) · [언리얼 프로젝트](Seoul/Seoul.uproject) · [C++ 소스 코드](Seoul/Source/Seoul) · [도구](Seoul/Tools) · [테스트](Seoul/Tests) · [기술 문서](Seoul/README.md)

지도에는 © [OpenStreetMap 기여자](https://www.openstreetmap.org/copyright)의 데이터와 서울특별시 공공데이터가 포함되어 있습니다. 출처 표시 방법과 데이터별 이용 조건은 [자료 출처 및 에셋 라이선스](Seoul/CREDITS.md)를 참고하세요. 현재 저장소 전체에 적용되는 소프트웨어 라이선스는 별도로 지정되어 있지 않습니다.

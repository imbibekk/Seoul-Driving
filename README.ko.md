<p align="center">
  <a href="https://seoul-driving.vercel.app/?lang=ko"><img src="Web/public/seoul-driving-game.png" width="180" alt="서울 드라이빙 게임 시작하기"></a>
</p>

<h1 align="center">서울 드라이빙 게임</h1>

<p align="center"><strong>실제 데이터를 바탕으로 만든 3D 서울을 직접 달려 보세요.</strong></p>

<p align="center">
  🎮 <a href="https://seoul-driving.vercel.app/?lang=ko"><strong>웹에서 플레이</strong></a> ·
  🎬 <a href="https://github.com/imbibekk/Seoul-Driving/releases/tag/seoul-in-game-4k">4K 시네마틱 영상 보기</a> ·
  <a href="README.md">English</a>
</p>

## 우리가 꿈꾸는 서울

누구나 자유롭게 둘러보고, 실험하고, 함께 만들어 갈 수 있는 가상의 서울을 만들고 있습니다. 게임 개발부터 AI 에이전트 평가, 시뮬레이션, 도시 연구까지 같은 3D 도시에서 시작할 수 있도록 하는 것이 목표입니다.

| 25개 | 425개 | 70만 개 이상 | 286개 |
|:---:|:---:|:---:|:---:|
| 자치구 | 행정동 | 건물 외곽선 | [주행을 검증한 경로](docs/guide.ko.md#데이터와-검증) |

[![언리얼 엔진 버전에서 촬영한 60초짜리 서울 4K 영상 보기](docs/images/seoul-in-game.jpg)](https://github.com/imbibekk/Seoul-Driving/releases/tag/seoul-in-game-4k)

## 실제 데이터로 만든 도시

```mermaid
flowchart TD
    A["OpenStreetMap"] --> D["3D 서울"]
    B["서울 열린데이터광장"] --> D
    C["교통·대중교통 데이터"] --> D
    D --> E["웹 브라우저 · Three.js"]
    D --> F["언리얼 엔진 5"]
    E --> G["게임 · AI 에이전트 · 시뮬레이션"]
    F --> G
```

도로, 건물, 지형, 횡단보도, 대중교통 노선을 지리 정보에 맞춰 구현했습니다. 실시간 교통 관측값이 있는 곳에서는 이를 시뮬레이션에 반영합니다. 일부 건물의 높이와 외관, 교통 흐름은 추정한 값입니다.

## 무엇을 만들 수 있나요?

| 분야 | 활용 예시 |
|---|---|
| 🎮 게임 | 배달 미션, 동네 탐방, 멀티플레이 드라이브 |
| 🤖 AI 에이전트 | 길 찾기, 주행, 공간 추론 능력 평가 |
| 🚦 시뮬레이션 | 차량 흐름, 보행자 이동, 대중교통 운행 |
| 🏙️ 도시 연구 | 보행 접근성과 도시 기반 시설 분석 |

## 시작하기

Node.js 24와 Git LFS를 설치한 뒤 아래 명령을 실행하세요. 로컬에서 플레이할 때는 API 키가 필요 없습니다.

```bash
git lfs install
git clone https://github.com/imbibekk/Seoul-Driving.git
cd Seoul-Driving/Web
npm ci
npm run dev
```

[웹 버전 가이드](Web/README.md) · [언리얼 엔진](docs/guide.ko.md#언리얼-엔진-버전) · [AI 에이전트](docs/guide.ko.md#에이전트-실행하기) · [데이터 출처](Web/DATA.md)

## 함께 서울을 만들어 가요

개발자, 3D 아티스트, GIS 전문가, AI 연구자뿐 아니라 서울의 거리를 잘 아는 분이라면 누구나 참여할 수 있습니다.

실제와 다른 도로나 건물, 랜드마크를 발견하셨나요? 스크린샷과 함께 위치와 실제 모습이 어떻게 다른지 알려 주세요. 한국어와 영어 모두 환영합니다.

**[이슈 등록하기](https://github.com/imbibekk/Seoul-Driving/issues/new)** · **[코드 기여하기](docs/guide.ko.md#기여하기)**

---

지도 데이터 © [OpenStreetMap 기여자](https://www.openstreetmap.org/copyright) 및 서울특별시. [웹 자료 출처](Web/ATTRIBUTION.md) · [언리얼 및 영상 자료 출처](Seoul/CREDITS.md).

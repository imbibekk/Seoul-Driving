export type Locale = 'ko' | 'en';
export function resolveLanguage(query: string | null, saved: string | null): Locale | undefined {
  if (query === 'ko' || query === 'en') return query;
  if (saved === 'ko' || saved === 'en') return saved;
}

export let korean = false;
const listeners = new Set<() => void>();
export function onLanguageChange(refresh: () => void) {
  listeners.add(refresh);
}
export function setLanguage(locale: Locale) {
  korean = locale === 'ko';
  for (const refresh of listeners) refresh();
}
export function switchLanguage() {
  setLanguage(korean ? 'en' : 'ko');
}

// IDs, filenames, agent telemetry and the pilot's state machine stay language independent.
const translations: Record<string, string> = {
  'Seoul Driving Game':'서울 드라이빙 게임',
  'Gwanghwamun':'광화문','GWANGHWAMUN 광화문':'광화문','GWANGHWAMUN':'광화문','Seoul':'서울',
  'Dobong-gu':'도봉구','Dongdaemun-gu':'동대문구','Dongjak-gu':'동작구','Eunpyeong-gu':'은평구',
  'Gangbuk-gu':'강북구','Gangdong-gu':'강동구','Gangnam-gu':'강남구','Gangseo-gu':'강서구',
  'Geumcheon-gu':'금천구','Guro-gu':'구로구','Gwanak-gu':'관악구','Gwangjin-gu':'광진구',
  'Jongno-gu':'종로구','Jung-gu':'중구','Jungnang-gu':'중랑구','Mapo-gu':'마포구','Nowon-gu':'노원구',
  'Seocho-gu':'서초구','Seodaemun-gu':'서대문구','Seongbuk-gu':'성북구','Seongdong-gu':'성동구',
  'Songpa-gu':'송파구','Yangcheon-gu':'양천구','Yeongdeungpo-gu':'영등포구','Yongsan-gu':'용산구',
  'Myeongdong':'명동','Hongdae':'홍대','Gwangjang Market':'광장시장','Seongsu':'성수동',
  'COEX west gate':'코엑스 서문','Gangnam Station':'강남역','Apgujeong':'압구정동',
  'Dongdaemun DDP':'동대문디자인플라자','Namdaemun Market':'남대문시장',
  'Olympic Park N2':'올림픽공원 북2문','Yonsei Main Gate':'연세대학교 정문',

  'Interactive 3D Seoul driving game':'서울 3D 운전 게임','Interactive Seoul city view':'서울 도심 3D 화면',
  'Building your corner of the city…':'주변 거리를 불러오는 중…','Preparing nearby streets…':'주변 도로를 준비하는 중…',
  'Seoul city life':'서울 생활','Toggle chimes':'종소리 켜기 또는 끄기','Drive':'직접 운전',
  'View controls':'화면 설정','Traffic, buses and Gwanghwamun night market (V)':'교통 정보, 버스, 광화문 야시장 (V)',
  'City life':'서울 생활','Routes':'경로','Plan a drive (G)':'경로 선택 (G)','Map overview (M)':'지도 보기 (M)',
  'Overview':'전체 보기','Map view':'지도 보기','Driving camera (C)':'카메라 시점 변경 (C)',
  'Chase':'후방','Driver':'운전석','Elevated':'높은 시점','Hood':'보닛','Explore all Seoul':'서울 전역 둘러보기',
  'Seoul map':'서울 지도','Switch day and evening':'낮과 밤 전환','Daylight':'낮','Evening':'저녁',
  'Enable engine sound':'엔진 소리 켜기','Mute engine sound':'엔진 소리 끄기','Engine sound':'엔진 소리',
  'Help and credits':'도움말 및 출처','SEOUL, SOUTH KOREA':'대한민국 서울','EXPLORE SEOUL':'서울 탐방',
  'Your city.':'서울을','Your own route.':'달려 보세요.',
  'Start at Gwanghwamun, then explore all 25 districts. Real streets, rivers and hills.':'광화문에서 출발해 서울 25개 구를 누벼 보세요. 거리와 강, 산을 실제 지도에 맞춰 구현했어요.',
  'A real-map playground':'실제 지도 기반','자유 · FREE ROAM':'자유 주행','Take the wheel':'운전 시작',
  'Choose a route · AI drive':'경로 선택 · AI 주행','Gwanghwamun drive':'광화문 주행','Try a delivery':'배달 도전',
  'Trip progress':'주행 진행률','AI drive':'AI 주행','Download trip metrics':'주행 기록 내려받기','Report':'기록 저장',
  'End navigation':'안내 종료','Close':'닫기','SEOUL / 25 DISTRICTS':'서울 / 25개 자치구',
  'Plan a drive':'주행 경로 선택','From':'출발지','Destination':'목적지',
  '· Starting a route ends your current trip.':'· 새 경로로 출발하면 현재 주행이 종료됩니다.',
  'Traffic uses TOPIS patterns and recent observations where available. Vehicles, fallback signals and trains are simulated. The experimental pilot can get stuck. Steer or brake to take over at any time.':'교통 상황에는 TOPIS 통계와 최신 관측 자료를 활용합니다. 차량과 열차, 관측값이 없는 신호는 시뮬레이션으로 구현했습니다. 실험 중인 AI가 멈추면 방향을 조절하거나 브레이크를 밟아 직접 운전하세요.',
  'Gwanghwamun route progress':'광화문 주행 진행 상황','Local map with your location':'내 위치가 표시된 미니맵',
  'EXPLORING':'탐방 중','Move':'이동','Brake':'브레이크','Exit car':'내리기','Enter car':'타기','Interact':'상호작용',
  'Map':'지도','Reset':'출발지로','Ⅱ Pause':'Ⅱ 일시 정지','▶︎ Resume':'▶︎ 계속하기',
  'Map & credits':'지도 및 출처','Weather by Open-Meteo':'날씨 제공 Open-Meteo','Accelerate':'가속',
  'Steer left':'왼쪽으로','Steer right':'오른쪽으로','Brake or reverse':'감속 또는 후진',
  'Enter / exit':'타기 / 내리기','Pause game':'일시 정지','Close Seoul map':'서울 지도 닫기',
  'EXPLORE THE CITY':'서울 탐방','All of Seoul.':'서울 전역','Loading the city map…':'서울 지도를 불러오는 중…',
  'Seoul district map. Click a location to travel.':'서울 자치구 지도입니다. 원하는 위치를 누르면 이동합니다.',
  'Close help':'도움말 닫기','Explore Seoul':'서울 둘러보기',
  'G opens 286 routes. C cycles chase, elevated and hood views. Traffic and public transport are simulated. AI drive follows the same physics as manual driving.':'G 키로 286개 경로를 선택하고 C 키로 카메라 시점을 바꿀 수 있습니다. 교통과 대중교통은 시뮬레이션으로 구현했으며 AI 주행에도 직접 운전할 때와 같은 물리 법칙이 적용됩니다.',
  'Drive the mapped streets around Gwanghwamun, or step out and explore the square. The delivery starts at the Sejong Center and ends near the palace gate.':'광화문 주변을 달리거나 차에서 내려 광장을 걸어 보세요. 배달은 세종문화회관에서 시작해 광화문 옆에서 끝납니다.',
  'WASD / arrow keys':'WASD / 방향키','Drive or walk. S brakes, then reverses; W brakes while reversing.':'운전 또는 걷기. S로 감속 후 후진하고, 후진 중에는 W로 감속합니다.',
  'Brake / enter or exit / collect or deliver':'브레이크 / 승하차 / 물건 수령 또는 배달',
  "Chase / driver / elevated / hood camera. Drag to look around from the driver's seat":'후방 / 운전석 / 높은 시점 / 보닛. 운전석에서 화면을 드래그해 둘러보세요.',
  'Overview / return to starting point / pause':'전체 보기 / 출발지로 / 일시 정지','Drag / scroll in overview':'전체 보기에서 드래그 / 스크롤',
  'Orbit / zoom':'회전 / 확대 및 축소','Graphics quality':'그래픽 품질','Automatic':'자동','High detail':'고화질','Balanced':'균형',
  'A real place, interpreted':'지도 자료와 재현 범위','Building footprints and street paths:':'건물 외곽선과 도로 경로 출처',
  'Live Seoul':'실시간 서울','MIT license':'MIT 라이선스','Download the derived map data':'가공한 지도 데이터 내려받기','Back to Seoul':'서울로 돌아가기',
  'Return to starting point':'출발지로 돌아가기','The city is yours.':'자유 주행',
  'Follow Sejong-daero toward the palace. Press F to step out and explore the square.':'세종대로를 따라 광화문 쪽으로 달려 보세요. F 키로 차에서 내려 광장을 걸을 수 있어요.',
  'WASD to drive · F to get out · M for the map':'WASD 운전 · F 내리기 · M 지도',
  'The starting lane is occupied. Wait for traffic to clear.':'출발 차로에 차량이 있어요. 잠시 기다려 주세요.',
  'Back on Sejong-daero. Your delivery progress is kept.':'세종대로로 돌아왔어요. 배달은 이어서 진행할 수 있어요.',
  'BEHIND THE WHEEL':'운전 중','ON FOOT':'걷는 중','Close the map to enter or exit the car.':'지도를 닫고 타거나 내리세요.',
  'Stop the car before stepping out.':'차를 세운 뒤 내리세요.','There is no room to exit here. Move the car.':'내릴 공간이 없어요. 차를 조금 옮겨 주세요.',
  'On foot · WASD to walk · E at a delivery marker':'WASD 걷기 · 배달 표시 앞에서 E',
  'Walk back to your yellow car to get in.':'차 가까이 가서 탑승하세요.',
  'Walk around the obstacle to reach your car.':'장애물을 돌아 차로 가세요.','Back behind the wheel.':'다시 운전을 시작합니다.',
  'Package collected. Deliver it beside Gwanghwamun Gate.':'물건을 받았어요. 광화문 옆으로 배달하세요.',
  'Delivered! A little piece of Seoul, explored.':'배달 완료! 서울의 새로운 모습을 만났어요.',
  'Park, press F to step out, then E at the marker.':'주차 후 F로 내려 표시 앞에서 E를 누르세요.',
  'Move closer to the gold delivery marker.':'금색 배달 표시에 더 가까이 가세요.',
  'Choose “Try a delivery” to start a mission.':'‘배달 도전’을 눌러 시작하세요.',
  'End this delivery and start the Gwanghwamun drive':'배달을 종료하고 광화문 주행 시작',
  'Drive north to the Gwanghwamun stop line':'북쪽 광화문 정지선까지 주행',
  'Follow Sejong-daero toward the palace, or choose the Gwanghwamun drive.':'세종대로를 따라 궁궐 쪽으로 달리거나 광화문 주행을 선택하세요.',
  'Another delivery':'다음 배달','Restart delivery':'배달 다시 시작','A special delivery.':'특별한 배달',
  'Collect a package at the Sejong Center. Park by the gold marker, step out with F, and press E.':'세종문화회관의 금색 표시 옆에 주차하세요. F로 내린 뒤 E를 눌러 물건을 받으세요.',
  'Next stop: the palace.':'목적지는 광화문',
  'Bring the package to the gold marker beside Gwanghwamun. Step out and press E to deliver.':'광화문 옆 금색 표시까지 가세요. 차에서 내려 E를 누르면 배달이 완료됩니다.',
  'Seoul, delivered.':'배달 성공!','DELIVERY COMPLETE':'배달 완료','The driver view is unavailable. Showing the hood view.':'운전석 시점을 불러올 수 없어 보닛 시점으로 전환합니다.',
  'The Gwanghwamun route is unavailable. Reload to retry.':'광화문 경로를 불러오지 못했어요. 새로고침해 주세요.',
  'Wait for the nearby streets to finish loading.':'주변 도로를 불러올 때까지 기다려 주세요.',
  'The starting lane is occupied. Try again when traffic clears.':'출발 차로에 차량이 있어요. 잠시 후 다시 시도하세요.',
  'Follow the blue route north along Sejong-daero. Cross Jongno, pass the square, then stop before Sajik-ro. W accelerates · S brakes / reverses.':'파란 경로를 따라 세종대로에서 북쪽으로 가세요. 종로를 건너 광장을 지나면 사직로 앞에 정차하세요. W 가속 · S 감속 및 후진',
  'Could not load the route. Please try again.':'경로를 불러오지 못했어요. 다시 시도하세요.',
  'Paused. Take a breath.':'잠시 쉬어 가세요.','Back to the city.':'주행을 재개합니다.',
  'Audio is unavailable in this browser.':'이 브라우저에서는 소리를 재생할 수 없어요.',
  'First stop: the Sejong Center, west of the square.':'첫 목적지는 광장 서쪽의 세종문화회관입니다.',
  'Seoul time. Live weather unavailable; using the astronomical sun only.':'날씨 정보를 불러올 수 없어 서울 시각에 맞춘 태양 위치만 반영합니다.',
  'Lighting: Live Seoul (real sun, weather and fine dust) → Daylight → Evening':'조명 전환 · 실시간 서울(태양 위치, 날씨, 미세먼지) → 낮 → 저녁',
  'Edge of the mapped city. Turn back or press R.':'지도 끝입니다. 돌아가거나 R을 누르세요.','Easy there. Reverse to get clear.':'천천히 후진해 빠져나오세요.',
  'Map connection lost. Retrying…':'지도 연결이 끊겼어요. 다시 연결하는 중…','Opening nearby streets…':'주변 도로를 불러오는 중…',
  'Past the stop line · Rejoin the marked approach':'정지선을 지났어요 · 표시된 진입로로 돌아가세요',
  'Return to the blue route':'파란 경로로 돌아가세요','Stop behind the white line':'흰색 정지선 앞에서 정차','Sejong-daero northbound':'세종대로 북쪽 방향',
  'GWANGHWAMUN DRIVE':'광화문 주행','Arrived at Gwanghwamun':'광화문 도착',
  'The palace is ahead. Press F to step out, or keep exploring Seoul.':'앞에 경복궁이 있어요. F 키로 내리거나 계속 서울을 둘러보세요.',
  'ROUTE COMPLETE':'주행 완료','Arrived at Gwanghwamun · Press F to explore the square.':'광화문 도착 · F로 내려 광장을 둘러보세요.',
  'Gwanghwamun drive complete.':'광화문 주행을 마쳤어요.','Street view':'거리 보기','Collect package':'물건 받기','Deliver package':'배달하기',
  'Travel already in progress':'이미 이동 중입니다.','Arrival lane is occupied. Please try again in a moment.':'도착 차로에 차량이 있어요. 잠시 후 다시 시도하세요.',
  'Explore the mapped streets. Open Seoul map to visit another district, or R to return to Gwanghwamun.':'서울 지도에서 다른 지역을 선택하거나 R을 눌러 광화문으로 돌아가세요.',
  'Opening nearby streets. Try again in a moment.':'주변 도로를 불러오는 중입니다. 잠시 후 다시 시도하세요.',
  'Route directory unavailable. Try again.':'경로 목록을 불러오지 못했어요. 다시 시도하세요.',
  'Wait for nearby streets to load.':'주변 도로를 불러올 때까지 기다려 주세요.','Invalid route':'잘못된 경로입니다.',
  'Route unavailable.':'경로를 사용할 수 없어요.','Starting lane blocked. Choose another origin.':'출발 차로가 막혀 있어요. 다른 출발지를 선택하세요.',
  'Pilot on · steer or brake to take over':'AI 주행 중 · 방향을 조절하거나 브레이크를 밟으면 직접 운전할 수 있어요.',
  'Follow the blue line on the map':'지도의 파란 선을 따라가세요.','Take over':'직접 운전',
  'Blocked · steer around':'전방 막힘 · 우회하세요','Traffic ahead':'전방 차량 주의','Red signal':'적색 신호','C-ITS signal':'C-ITS 신호',
  'Continue':'계속 주행','Arrived':'도착','Return to route':'경로로 복귀하세요','Backing up':'후진 중',
  'Gwanghwamun · Starting point':'광화문 · 출발지','Choose a district or click the map to travel to its nearest mapped road.':'자치구를 선택하거나 지도를 누르면 가까운 도로로 이동합니다.',
  'No unobstructed road nearby. Select another map point.':'주변에 진입할 도로가 없어요. 다른 위치를 선택하세요.',

  // Help and attribution text is split at the original links.
  ". Heights use mapped values where available and estimates elsewhere. Landmark models, fa\u00e7ades, trees, lighting and distant hills are artistic interpretations. Traffic uses simulated signal timing. Seoul Metropolitan Government provides the":
    ". 건물 높이는 자료가 있는 곳은 기록값을, 그 밖의 곳은 추정값을 사용했습니다. 랜드마크 모형, 외벽, 나무, 조명, 먼 산은 창작 요소입니다. 교통 신호는 시뮬레이션을 사용하며, 서울시가 제공한",
  "crossing locations":
    "횡단보도 위치",
  "and":
    "및",
  "junction facility register":
    "교차로 시설물 대장",
  ". New entrance piers, planters and square pedestrians are solid; trees and other small street furniture are decorative. Terrain uses Mapzen / USGS elevation data sampled at 50 metres, with a flattened Gwanghwamun starting area. Bridges and interchanges are simplified. Tunnel routes are mapped; their depth, walls and lighting are modelled estimates. Noise tunnels, market arcades and park pavilions follow mapped outlines with inferred frames. This is not a survey or navigation map.":
    "을 반영했습니다. 진입부 기둥, 화분, 광장 보행자에는 충돌 판정을 적용했고, 나무와 작은 시설물은 장식입니다. 지형은 Mapzen과 USGS의 고도 자료를 50m 간격으로 추출해 만들었으며 광화문 출발 구역은 평탄화했습니다. 다리와 교차로는 단순화했고 터널 경로는 지도에 맞추되 깊이, 벽, 조명은 추정했습니다. 방음터널과 시장 아케이드, 공원 정자는 지도 외곽선에 맞춰 골조를 추정했습니다. 측량이나 실제 길 안내에는 사용할 수 없습니다.",
  "The":
    "",
  "lighting mode places the sun where it actually is over Seoul City Hall right now (NOAA solar equations, Korea Standard Time) and applies the current weather and fine-dust reading from":
    "모드는 한국 표준시와 NOAA 태양 위치 계산식을 이용해 서울시청 상공의 현재 태양 위치를 재현합니다. 날씨와 초미세먼지 농도는",
  "(CC BY 4.0; air quality from CAMS). Overcast skies, rain or snow, wet roads and yellow-grey PM2.5 haze follow that reading; only Seoul's fixed coordinates are requested. Mountain cover, granite outcrops and street trees use a palette for the current month. Click the lighting button to switch to fixed Daylight or Evening. Road paint follows Korean convention: yellow separates opposing traffic, blue outlines mapped bus-only lanes.":
    "자료를 사용합니다(CC BY 4.0, 대기질은 CAMS 제공). 서울의 고정 좌표로만 조회하며, 흐린 하늘과 비, 눈, 젖은 도로, 미세먼지로 인한 연무를 표현합니다. 산과 바위, 가로수의 색은 월별로 바뀝니다. 조명 버튼을 누르면 낮이나 저녁으로 고정할 수 있습니다. 황색 선은 반대편 차로를, 청색 선은 버스 전용차로를 구분합니다.",
  "Shop signs show the real names of 96,632 businesses mapped in OpenStreetMap (caf\u00e9s, restaurants, clinics, banks, convenience stores\u2026), placed on the shopfront nearest each mapped point; chain colours are approximations without logos, and bays with no mapped business show generic Korean category signs. Hillsides carry modelled Korean red pine and oak forest on mapped woodland, mountain parks and steep high ground. Six central buildings have individually authored roof details; these are interpretations, not surveyed roof models. Terrain clipping is adapted from":
    "OpenStreetMap에 등록된 카페, 식당, 의원, 은행, 편의점 등 96,632곳의 상호를 가장 가까운 점포에 표시했습니다. 체인점은 로고 없이 비슷한 색상으로 표현했고 상호 정보가 없으면 한글 업종 간판을 달았습니다. 숲과 산지 공원, 가파른 고지대에는 소나무와 참나무를 배치했습니다. 도심 건물 여섯 곳의 옥상은 직접 디자인했습니다. 지형 자르기에는",
  "Procedural Tokyo by Yong Su":
    "Yong Su의 Procedural Tokyo",
  "), which also informed worker streaming and shared light maps. Surface textures and sky lighting:":
    ")를 응용했으며 워커 기반 데이터 로딩과 공유 라이트맵도 이 프로젝트를 참고했습니다. 표면 질감과 하늘 조명 제공",
  ". Landmark silhouettes use mapped locations and published heights. Terrain: Mapzen Terrain Tiles, USGS SRTM / GMTED2010 and NOAA ETOPO1. Built with Three.js.":
    ". 랜드마크 윤곽은 지도상의 위치와 공개된 높이를 반영했습니다. 지형 자료는 Mapzen Terrain Tiles, USGS SRTM / GMTED2010, NOAA ETOPO1을 사용했습니다. Three.js로 제작했습니다.",
};

export function t(text: string): string {
  if (!korean) return text;
  if (Object.hasOwn(translations, text)) return translations[text];
  // Bilingual labels in the landmark and monument data.
  return text.match(/^[A-Za-z0-9 &-]+ · ([0-9가-힣 ]+)$/)?.[1] ?? text;
}

export function cueLabel(cue: string) {
  if (!korean) return cue;
  const turn = /^(Left|Right) in (\d+) m$/.exec(cue);
  return turn ? `${turn[2]}m 앞에서 ${turn[1] === 'Left' ? '좌회전' : '우회전'}` : t(cue);
}

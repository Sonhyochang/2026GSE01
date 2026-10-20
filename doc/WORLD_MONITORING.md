# 로컬 월드 모니터링 및 7개 마을

2026-10-20 주거·우편·이주 확장 반영. 빌드와 실행 확인은 사용자가 진행한다.

## 사용 방법

1. Visual Studio에서 프로젝트를 빌드한다. 모니터링 C++ 소스와 Winsock 라이브러리가 포함되어 있다.
2. 빌드 후 실행 파일 옆 `Monitoring` 폴더로 HTML·CSS·JavaScript가 자동 복사된다.
3. 게임을 실행한다. 콘솔에 `[Monitor] http://127.0.0.1:8765/`가 표시된다.
4. 로컬 브라우저에서 **http://127.0.0.1:8765/**를 연다.
5. 상태는 약 1초마다 JSON 메시지로 수신한다. 게임을 종료하면 연결 끊김으로 표시하고 마지막 상태를 남긴다.

추가 서버 설치, Python, Node, npm, 인터넷 연결은 필요하지 않다.
프로젝트의 `monitoring/index.html`을 직접 열 수도 있다. 기본 로컬 게임 주소에 연결하며 파일 Origin에 한해 읽기를 허용한다.
다른 포트를 사용하려면 `GSE_MONITOR_PORT` 환경변수에 1024~65535 범위의 포트를 설정한 프로세스에서 게임을 실행한다.
실행 중 포트 변경은 지원하지 않는다. 포트를 바꾸면 콘솔의 주소를 열거나 HTML의 연결 주소를 수정한다.

게임이 실행되지 않은 경우, 모니터링 파일 누락, 포트 점유, Winsock 시작 실패 시 실시간 수신은 불가능하다.
모니터링이 시작되지 않아도 게임 시뮬레이션은 계속한다. 포트 점유/소켓 오류는 콘솔을 확인한다.
복수 게임 프로세스를 실행할 때는 서로 다른 포트를 사용한다.

## 화면

- 전체: 마을 수, 등록/생존 NPC 수, 전체/생존/리젠 대기 몹 수, 거래·NPC 사망 누계.
- 마을: 소속 인구, 현재 체류 인구, 경비·수배자, 자산·평균 체력·깨달음, 권역 몹, 누적 거래, 시세.
- NPC: 이름, 소속 마을, 직업, 현재 행동, 체력, 총자산, 수배, 깨달음.
- 상세: 위치/거점, 목표, 기력, 돈·인벤토리, 장비·숙련, 관계·범죄·가중치 15종 및 판단 점수.
- 지도: 세계 좌표 기준 마을과 NPC/몹/플레이어 분포. NPC 점을 눌러 상세 상태를 연다.
- 몹: 개체별 식별자, 권역, 체력, 생존 및 남은 리젠 시간.
- 사건: 게임의 최근 알림 4개. 전체 사건 이력은 기존 프로파일러 events.log에서 확인한다.
- JSON: 원문 보기, 현재 상태 다운로드, 저장한 JSON 불러오기.

NPC 검색·마을/직업 필터 및 체력/자산/수배 정렬을 지원한다.
스냅샷을 불러오면 실시간 연결을 닫고 저장 시점의 상태로 표시한다. 연결 버튼을 누르면 실시간으로 돌아간다.
연결 장애와 3.5초 이상의 갱신 지연을 구분한다. 파일의 저장 시각을 현재 시각으로 바꾸지 않는다.
불러오기 파일은 10MB 이하이며 지원하는 버전/필수 숫자·문자열·개수·식별자를 검사한다.

## 마을과 이름

총 **7개 마을, 초기 주민 210명, 주택 252채, 몹 56개체**로 구성한다.
마을당 사냥꾼 6, 약탈자 3, 상인 5, 수행자 4, 경비 6, 주민 4, 전령 2명이며 각자 집 한 채를 소유한다.
초기 빈집은 마을당 6채다. 마을 소속은 이주 도착 시 바뀌며, 전승자는 추가 인구다.

| 마을 | 중심 좌표 | 이름의 성씨 | 생활 특성 |
|---|---|---|---|
| 솔내 | (0,0) | 김 | 중앙 교류 거점 |
| 해담 | (-56,0) | 박 | 거래 |
| 청월 | (-28,48) | 최 | 수행 |
| 바람재 | (28,48) | 정 | 사냥 |
| 산밀 | (-28,-48) | 강 | 사냥·채집 |
| 연하 | (28,-48) | 윤 | 거래·수행 |
| 별마루 | (56,0) | 한 | 복합 생활 |

30개 이름: 도윤, 세린, 무진, 백호, 연화, 하진, 법운, 도현, 유신, 준서, 시우, 아라, 태겸, 보라,
하람, 지아, 차돌, 미령, 은재, 수연, 혜원, 소명, 건우, 지훈, 강진, 태오, 다솜, 나린, 봉수, 길찬.
성씨와 결합해 김도윤·박도윤처럼 전체 이름을 구분한다. 이주해도 이름과 Actor ID를 유지한다.

지도는 JSON의 `navigation_radius`를 읽어 ±88 범위를 표시한다. 주택 사각형에 마우스를 올리면 소유자를 확인할 수 있다.
마을 카드에는 빈집·전입/전출 예정·현지에 전달된 최신 소식의 출처를 표시한다.
NPC 상세에는 집 번호·이주 목적지·이유·들었던 소식(경로, 경과 시간, 유효 여부)이 표시된다.
우편 표는 진행 중인 편지 우선으로 최근 24통을 보여준다. 전체 보유 이력은 JSON에 있다.

자세한 규칙과 로그 항목은 [SETTLEMENTS_AND_MIGRATION.md](SETTLEMENTS_AND_MIGRATION.md)를 참고한다.

## 메시지와 엔드포인트

| URL | 용도 | 형식 |
|---|---|---|
| `/` | 모니터링 HTML | text/html |
| `/api/state` | 최신 전체 상태 1회 조회 | application/json; charset=utf-8 |
| `/api/events` | 지속적으로 전체 상태 수신 | text/event-stream; UTF-8 |

SSE는 `event: state`, `id: 전송번호`, `data: 한 줄 JSON`으로 보낸다.
브라우저 `EventSource`가 이 메시지를 받고 `JSON.parse`로 읽는다. 재연결 시 최신 전체 상태를 보내므로 이전 변경 메시지를 재생할 필요가 없다.
표준 SSE의 이벤트·재연결 동작은 [MDN 문서](https://developer.mozilla.org/en-US/docs/Web/API/Server-sent_events/Using_server-sent_events)를 따른다.

최상위 필드:

| 필드 | 의미 |
|---|---|
| schema_version | 현재 1. 메시지 계약 버전 |
| type / scope | world_state / overworld |
| session_id | 게임 프로세스·실행 구분. 재실행 시 달라짐 |
| sequence | 세션 내 스냅샷 순번 |
| generated_unix_ms | 게임에서 상태를 수집한 Unix ms |
| world_time_s | 게임의 NPC 시뮬레이션 시간 |
| update_interval_ms | 기본 1000 |
| navigation_radius / navigation | NPC 활동 격자 반경, 누적 A* 질의·확장 노드·대체 경로·탐색 시간 |
| roads / houses / letters | 도로 구간, 개인 주택 소유·예약, 편지 배달 상태 |
| totals | 마을·NPC·몹·리젠·유품 개수, 거래·사망 누계, 게임의 월드 안정도 |
| villages | 실제 마을별 집계 배열 |
| npcs | 전체 NPC 상태 배열 |
| mobs | 전체 오픈월드 몹 상태 배열 |
| player | 오픈월드 플레이어 존재·위치·체력·수배 |
| events | 최근 알림 문자열 배열 |

NPC와 몹의 `id` 및 목표 `target.id`는 **문자열**이다. JavaScript의 정수 정밀도를 넘는 Actor ID도 보존한다.
NPC의 `weights` 키는 survival, wealth, aggression, plunder, trade, hunt, exploration, enlightenment, faith, loyalty, fear, greed, mercy, social, crime이다.
`scores` 키는 idle, hunt, trade, attack, plunder, escape, rest, meditate, patrol, explore, heal이다.
문자열은 UTF-8이며 따옴표·역슬래시·제어 문자를 JSON 규칙에 따라 이스케이프한다. 숫자는 locale-independent하게 출력한다.

연동 예시:

```javascript
const events = new EventSource("http://127.0.0.1:8765/api/events");
events.addEventListener("state", event => {
    const world = JSON.parse(event.data);
    console.log(world.npcs, world.villages, world.totals);
});
```

이 예시는 같은 로컬 서버에서 제공하는 페이지 또는 지원하는 file:// HTML 기준이다. 임의의 외부 웹사이트 Origin은 허용하지 않는다.
서버는 127.0.0.1에만 바인딩하고 GET 조회만 제공한다. 파일 경로는 정해진 HTML/CSS/JS 경로만 응답한다.
게임을 수정하는 HTTP 명령은 제공하지 않는다.

## 집계 기준

- 소속 주민: NpcState.villageId가 해당 마을인 NPC. 외출·수행·약탈 중인 NPC도 소속에 포함한다.
- 현재 체류: 실제 위치가 마을 중심 ±radius 사각형 안에 있는 생존 NPC. 소속과 다를 수 있다.
- 자산: 소지금 + 인벤토리 수량×소속 마을 현재 시세. 장착 장비의 평가액은 포함하지 않는다.
- 마을 치안: `clamp(100 - 현재 체류 수배자×18 - 사망한 소속 주민×4, 0, 100)`의 모니터링 집계값.
- 월드 안정도: 기존 게임의 m_Stability, 60초마다 갱신. 마을 치안과 계산 범위/갱신 주기가 다르다.
- 몹 권역: 몹의 리젠 거점과 가장 가까운 마을. 마을 안에 몹이 서 있다는 의미가 아니다.
- 리젠 대기: hp<=0인 몹. NPC는 즉시 부활하기 때문에 다음 스냅샷에서 사망 상태를 보지 못할 수 있다. 누적 NPC 사망 횟수로 사건을 확인한다.
- 원정: 레벨 1 몬스터는 이 모니터의 몹 수에 포함하지 않는다. 현재 범위는 계속 갱신되는 오픈월드다.

NPC 경제와 모니터 상태는 이번 게임 실행 동안 유지한다. 모니터링 JSON 다운로드는 읽기용 자료이며 게임 저장/복구 파일이 아니다.

## 구조·성능과 점검 범위

- `LivingWorldMonitoring.cpp`: 시뮬레이션 스레드에서 일관된 상태를 수집하고 JSON을 만든다. 약 1초 주기.
- `WorldMonitor.h/cpp`: Winsock HTTP/SSE 서버. 별도 스레드들이 불변 JSON 복사본을 전송한다.
- `monitoring/index.html`, `dashboard.js`, `style.css`: 로컬 HTML 화면, JSON 수신·검사·표시.
- 서버는 최신 상태 하나만 보관하고 느린 수신자에게 과거 상태를 무한히 쌓지 않는다. 접속은 최대 16개이며 완료된 연결 스레드는 정리한다.
- 요청 헤더 크기와 파일 크기를 제한하고 송수신 timeout을 설정한다. timeout은 [Winsock 문서](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-setsockopt)의 ms 단위를 따른다.
- 종료 시 listener와 클라이언트 작업을 중단·회수한다. 네트워크 작업 중 live Actor/SceneGraph/OpenGL에 접근하지 않는다.
- JSON 직렬화·스냅샷 갱신의 CPU 비용은 0이 아니다. NPC 210명과 주택·편지·소식 데이터가 추가되므로 기존 update_ms/scene_update_ms 및 FPS 로그를 함께 비교한다.

이번 작업에서는 소스·프로젝트 파일 참조·변경 형식을 점검했다. 빌드·게임 실행·브라우저 결과 확인은 수행하지 않았다.
사용자가 빌드 후 확인할 항목: 7개 마을/210명(+전승자)/56몹/252주택 집계, 마을별 거래와 부활 인구 유지, 한국어 이름, JSON 원문,
실시간 연결·게임 종료/재실행·재연결, JSON 저장/불러오기, 포트 점유 실패 시 게임 정상 지속.


## 2026-10-13 활 상태

`player`에 `auto_attack`(토글), `attack_active`(발사 허용 상태), `bow_range`,
`bow_cooldown_s`, `bow_target_id`(문자열), `arrows`(살아 있는 화살 수)를 추가했다.
기존 JSON 버전 1의 선택 필드 확장이며 NPC/마을/몹 계약은 유지한다.

## 2026-10-20 추가 JSON 필드

`schema_version: 1`을 유지하는 추가 필드다. 기존 스냅샷은 주거/우편 정보 없이도 읽을 수 있다.

- `totals`: houses, homes_occupied, homes_reserved, letters_pending, letters_delivered, migrations.
- `villages[]`: houses, vacant_homes, incoming, outgoing, known_news.
- `npcs[]`: home_id, reserved_home_id, migration_target, migration_target_name, migration_reason, letter_id, known_news.
- `houses[]`: id, village_id, resident_id, reserved_by, owner_name, position, entrance.
- `letters[]`: id, from, to, carrier_id, carrier_name, state(queued/carried/delivered), elapsed_s, news.
- `known_news[]` / `letters[].news`: 소식 ID, 원본 마을, 원본 생성 후 age_s, 마지막 수신 시각 received_at_s, 전달 경로 via, fresh, 치안/장사/사냥/수행 지표 및 주민·빈집 수.
- `job_key`에 courier, `action_key` 및 scores/actions에 deliver·migrate 추가. 배열 크기는 C++ enum Count를 따른다.

주택·편지·NPC 식별자는 JSON 문자열이다. 편지는 완료 시 elapsed_s가 고정되고 미배달 상태에서는 계속 증가한다.
모니터는 관찰용이므로 전체 상태를 볼 수 있으나 NPC의 판단은 각자 `known_news`에 실제 전달된 정보만 사용한다.
빌드·게임 실행·브라우저 결과 확인은 수행하지 않았다.

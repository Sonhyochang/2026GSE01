# Actor와 SceneGraph 구조

레벨 1의 플레이어, 적·보스, 발사체, 드롭, 지형, 장식물, 공격 예고, 사거리 표시,
떠오르는 글자와 HUD를 Actor로 관리합니다. 하나의 캐릭터를 구성하는 사각형·삼각형 같은
렌더링 기본 도형은 해당 Actor의 표현이며, 각각을 별도 Actor로 만들지는 않습니다.

기존 마을도 `RenderActor`를 통해 동일한 SceneGraph에 연결했습니다. 플레이어 이동은
Actor의 Update에서 수행하며, 청크별 지형·장식물은 청크가 로드될 때 생성하고
언로드될 때 부모와 함께 제거합니다. 전승자와 기존 저장 파일 형식은 유지합니다.

## 역할 구분

| 모듈 | 역할 |
| --- | --- |
| `Actor` | 식별자, 부모, 로컬/월드 좌표, 스케일, 활성·표시 상태, Update/Draw, 삭제 요청 |
| `SceneGraph` | Actor 단독 소유, 계층 관리, 재부모화, 갱신 단계, 그리기 순서, 지연 삭제 |
| `SceneView` | 카메라를 기준으로 하는 2.5D 투영, 화면 범위 확인, 원·막대 그리기 |
| `GameplayWorld` | Actor가 사용하는 월드 서비스 인터페이스. Actor는 LevelOne에 의존하지 않음 |
| `PlayerActor.cpp` | 이동, 피격, 성장 보상, 아이템 효과, 자동 조준·발사 WeaponActor |
| `EnemyActor.cpp` | 적 이동, 보스 패턴, 피격과 적 렌더링 |
| `EffectActors.cpp` | ProjectileActor, DropActor, WarningActor, FloatingTextActor |
| `WorldActors.cpp` | TileActor, PropActor, RingActor |
| `PlayerProgression` | 체력·공격력·쿨타임 등 성장 수치와 드롭 종류 |
| `NavigationMap` | 45×45 지형 생성, 이동 가능 검사, 시야 검사, 연결 경로와 공유 길찾기 정보 |
| `LevelOneHud` | 레벨 1 UI와 미니맵 |
| `LevelOne` | 입장·종료, Scene 구성, 스폰, 처치 보상, 보스 각성·클리어 규칙 |
| `PrototypeScene` | 기존 마을의 Actor 배치, 청크 수명 연결, 플레이어 이동 및 전승자 표현 |
| `RenderActor` | 기존 렌더링·갱신 함수를 Actor로 연결하는 어댑터 |

## 계층 구성

```text
레벨 1 SceneGraph
├─ Terrain
│  └─ TileActor ...
├─ Scenery
│  ├─ PropActor (나무·바위) ...
│  ├─ Camp
│  │  ├─ PropActor (모닥불)
│  │  └─ RingActor (야영지 표시)
│  └─ Boss arena
│     ├─ PropActor (제단)
│     └─ RingActor (보스 구역)
├─ Gameplay
│  ├─ PlayerActor
│  │  ├─ WeaponActor
│  │  └─ RingActor (사거리·자석 범위)
│  ├─ EnemyActor ...
│  ├─ ProjectileActor ...
│  ├─ DropActor ...
│  ├─ WarningActor ...
│  └─ FloatingTextActor ...
└─ LevelOneHud

마을 SceneGraph
├─ Chunk ...
│  └─ 지형 RenderActor ...
│     └─ 나무·바위·사찰·등불 RenderActor
├─ 집·마을지기·전승자 RenderActor ...
├─ 플레이어 RenderActor
├─ 안개 RenderActor ...
└─ HUD RenderActor
```

## 좌표와 계층

- `SetLocalPosition`은 부모 기준 좌표를, `SetWorldPosition`은 최종 월드 좌표를 설정합니다.
- 부모 위치와 양수 스케일을 자식에게 상속합니다. 회전 변환은 현재 포함하지 않습니다.
- 월드 좌표는 double을 사용하고, 카메라 상대 좌표를 계산한 뒤 화면 좌표로 변환합니다.
- `Reparent(childId, parentId)`는 기본적으로 월드 위치·스케일을 유지합니다.
  세 번째 인자에 false를 전달하면 기존 로컬 좌표·스케일을 유지합니다.
- 자신이나 자손을 부모로 지정하는 순환 관계, 삭제된 부모에 대한 연결은 거부합니다.
- 부모의 비활성화·숨김·삭제는 자손에도 적용됩니다. 숨김만으로 갱신을 중단하지는 않습니다.
- 지형의 충돌 정보는 NavigationMap이 소유합니다. SceneGraph에서 지형 Actor를 이동하는
  작업만으로 충돌 지형이 바뀌지는 않습니다. 지형 편집 기능을 추가할 때 함께 갱신해야 합니다.

## 생성·삭제와 갱신

Actor는 `SceneGraph::Spawn<T>(parentId, 생성자 인자...)`로 생성합니다.
부모 ID 0은 Scene의 최상위 배치를 의미합니다. 생성자에서 설정하는 좌표는 로컬 좌표입니다.
다른 부모 아래에 월드 좌표로 생성해야 한다면 Spawn 반환값에 SetWorldPosition을 호출합니다.

```cpp
auto& group = scene.Spawn<Actor>(0, "Moving group");
group.SetLocalPosition({5, 3});

auto& tree = scene.Spawn<PropActor>(
    group.Id(), ActorPosition{1, 0}, PropActor::Kind::Tree);
// 나무의 월드 좌표: (6, 3)

scene.Reparent(tree.Id(), 0); // 화면상의 위치 유지
tree.Destroy();              // 삭제 요청; 직접 delete하지 않음
scene.CollectGarbage();      // 안전한 프레임 경계에서 실제 제거
```

SceneGraph만 unique_ptr로 Actor를 소유합니다. 여러 프레임 동안 참조할 때는 ActorId를
보관하고 Find로 조회합니다. Clear 후에도 ID를 재사용하지 않아 이전 ID가 새 Actor를
가리키지 않습니다. Actors<T>()의 포인터 목록은 해당 처리 중에만 사용하고,
CollectGarbage 이후까지 보관하지 않습니다.

각 Update 단계는 시작 시의 Actor ID와 계층 깊이를 기록하고 부모부터 순회합니다.
그 단계에서 생성한 동일 단계의
Actor는 다음 호출부터 갱신되고, 나중 단계에 속한 Actor는 같은 프레임에 갱신될 수 있습니다.
삭제 요청은 즉시 조회·그리기·갱신에서 제외되며 실제 메모리 제거는 순회가 끝난 뒤 수행합니다.
부모를 삭제할 때는 자손 목록까지 확정한 뒤 제거합니다.

레벨 1의 갱신 순서는 다음과 같습니다.

1. 떠오르는 글자 수명 → 플레이어 이동과 타이머
2. 스폰 및 공유 길찾기 정보 갱신
3. 적·보스 → 공격 예고 → 무기 → 발사체
4. 처치 보상·보스 각성·클리어 판정 → 아이템 습득
5. 삭제된 Actor 정리

플레이어가 사망하면 이후 전투 단계를 중단합니다. 발사체 단계에서의 보스 사망 보상과
클리어 판정은 그 단계가 끝난 뒤 처리해, 플레이어 사망을 승리로 덮어쓰지 않습니다.

## 그리기와 기존 렌더러

Ground → GroundEffect → World → Projectile → Atmosphere 순으로 월드를 그린 다음
HDR/Bloom 후처리를 적용합니다. Overlay(떠오르는 글자)와 Hud는 후처리 이후에 그립니다.
지형과 월드 오브젝트는 월드 x+y를 기준으로 정렬합니다. 같은 깊이에서는 sortOrder와
ID로 순서를 고정해, 드롭·적·플레이어의 겹침 순서를 유지합니다.
지형·월드 Actor는 화면 밖이면 그리기 목록에서 제외합니다.

Actor는 Renderer의 기존 도형 API를 사용합니다. GPU 메시 캐시와 독립 .vs/.fs 파일은
그대로 사용하며, Actor마다 메시나 셰이더를 중복 생성하지 않습니다.

## 확인 상태

소스 연결, 프로젝트 파일 등록, 서식과 변경 내역을 점검했습니다.
사용자 요청에 따라 빌드, 게임 실행, 실행 결과 확인은 수행하지 않았습니다.
사용자 확인 항목: 마을 청크 이동·사망 후 전승자 생성, 레벨 1 입장·재입장, 자동 공격,
보스 각성·클리어, 아이템 습득, HUD와 Bloom, 종료 후 기존 저장 데이터 복원.

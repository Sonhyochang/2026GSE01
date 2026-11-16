# GLB 모델 로더와 스켈레탈 애니메이션

2026-11-16: 동물 7종과 레벨 1 일반 몹 연결은 [ANIMAL_MODEL_ANIMATION.md](ANIMAL_MODEL_ANIMATION.md)를 따른다.

2026-11-10: 주인공과 주민의 v2 리그 연결은 [RIGGED_CHARACTER_INTEGRATION.md](RIGGED_CHARACTER_INTEGRATION.md)를 따른다. 아래의 초기 정적 키트 설명보다 이 확장 규칙이 우선한다.

2026-10-20. 미술 원본은 `art/lowpoly_kit_v1/README.md`, `asset_catalog.json`,
`npc_appearance_presets.json`의 규칙을 따른다. 빌드·게임 실행·렌더링 확인은 사용자가 진행한다.

## 로딩 흐름

Blender `.blend`는 편집 원본이고 런타임에는 내보낸 glTF 2.0 `.glb` 또는 `.gltf`를 읽는다.
게임에 Blender 설치나 Blender 프로세스가 필요하지 않다.

1. `AssetLibrary`가 카탈로그와 외형 프리셋을 읽는다.
2. `mesh` ID와 `(slot, index)`를 파일에 연결한다. 파일명 `_01`, glTF mesh 배열 순번은 슬롯 인덱스로 사용하지 않는다.
3. `GltfAsset`이 파일을 한 번 파싱하고 버퍼·accessor·primitive·노드·스킨·애니메이션을 공통 자산으로 보관한다.
4. `ModelRenderer`가 공통 기하를 GPU 아틀라스에 캐시한다. NPC마다 메시를 복제하지 않는다.
5. 프레임마다 인스턴스 변환·옷감/피부색·본 행렬을 전달하고 `glDrawArraysInstanced`로 그린다.

파일 개수를 58개로 고정하지 않는다. 새 파일을 카탈로그에 등록하면 같은 경로로 로드한다.
같은 파일을 가리키는 여러 ID는 정규화된 경로로 CPU 캐시를 공유한다.
읽기 실패도 캐시하므로 실패한 파일을 매 프레임 다시 읽지 않는다.

## 에셋 위치와 다시 읽기

검색 우선순위:

1. `GSE_ASSET_ROOT` 환경변수가 지정한 키트 폴더.
2. 실행 파일의 상위 디렉터리에서 찾은 개발 저장소의 `art/lowpoly_kit_v1`.
3. 실행 파일 옆 `Assets/lowpoly_kit_v1`.

소스 저장소에서 실행하면 작업 중인 원본 폴더를 우선한다.
빌드 시 GLB/glTF/bin/JSON을 실행 파일의 Assets 폴더로 하위 경로를 유지해 증분 복사한다.
`.blend`와 프리뷰 이미지는 런타임 배포 대상이 아니다.

**F8**을 누르면 카탈로그·프리셋·CPU/GPU 캐시를 다시 읽는다.
내보내기가 끝난 후 사용한다. 파일이 잘못되었으면 콘솔과 events.log에서 원인을 확인하고 수정 후 F8을 누른다.
카탈로그 자체가 잘못된 경우 기존 라이브러리를 유지한다. 일부 GLB 실패는 그 자산을 사용할 때 기존 도형 표현으로 대체한다.
폴더를 매 프레임 검색하거나 Blender 파일을 자동 변환하지 않는다.
새 파일의 복사만으로 월드 배치가 생기지는 않으며 카탈로그 등록과 배치는 별도다.

## 현재 게임 연결

- 기본 NPC 210명: 생성 시 `village_id:resident_slot` 외형 키와 원본 전체 이름을 저장한다.
- 이름이 프리셋의 이름과 맞아야 적용한다. 이주 후에도 외형 키와 원본 이름을 유지한다.
- 전승 NPC: 직업과 전승 ID로 기존 프리셋 두 변형 중 하나를 선택한다. 외형 생성·영구 저장은 별도 확장 대상이다.
- 주택: 카탈로그 building 1/2, 시장: building 5, 나무: tree 1~4, 바위: rock 1~3.
- NPC 기준 배율 0.5는 GLB 키 3을 약 48픽셀(줌 1)의 화면 높이로 투영한다. 집·시장 0.48, 나무 0.6, 바위 0.5를 사용한다.
- 기존 마을·집·지형 충돌과 NPC 이동은 게임 규칙을 사용한다. 에셋의 AABB에서 충돌 메시를 자동 생성하지 않는다.
- 확대된 사찰의 고유 건축·대불은 기존 표현을 사용한다. 키트 법당·목탑 등도 로더/API로 불러올 수 있다.
- 몹 파일이 추가되면 카탈로그 `runtime_bindings`에 `boar` / `spirit` 역할을 연결해 기존 몹 Actor에서 사용할 수 있다.

```json
"runtime_bindings": {
    "boar": "MOB_Boar_01",
    "spirit": "MOB_Spirit_01"
}
```

위 ID는 예시다. 실제 해당 파일과 assets 항목을 추가하기 전에는 넣지 않는다.
모니터 JSON의 NPC에는 `appearance_key`, `appearance_source_name`을 추가했다.
외형 상태도 기존 NPC 사회와 마찬가지로 이번 실행에 연결되며 기존 전승 저장 형식을 변경하지 않았다.

## 좌표·재질·그리기

glTF의 **Y 위 / +Z 정면**을 월드의 X/Y 지면과 픽셀 높이에 투영한다.
Blender 축 변환은 내보내기에서 이루어지므로 로더에서 다시 Blender→glTF 회전을 적용하지 않는다.
각 파트는 발밑 원점과 동일한 루트 변환을 사용하며 노드 계층 변환을 한 번 적용한다.

glTF `baseColorFactor`와 카탈로그 팔레트는 linear RGB다.
`MAT_Cloth`와 `MAT_Skin`에 인스턴스별 팔레트를 적용하고 다른 재질은 공유한다.
현재 키트에 맞춘 단색 조명 경로이며 PBR 전체 구현은 아니다.
emissiveFactor와 KHR_materials_emissive_strength는 HDR/Bloom에 전달한다.
HDR을 끈 직접 렌더링에서는 표시 색상 변환을 한 번 적용한다.

모델 내부 가림을 위해 HDR 장면과 기본 창에 깊이 버퍼를 추가했다.
기존 2D 도형과 모델 사이에는 그리기 순서를 보존하는 배치 경계를 둔다.
같은 모델 실행 구간의 primitive 인스턴스는 정점 예산을 공유하고 남는 정점은 클리핑한다.
모델이 커서 예산 차이가 커지면 구간을 나눠 작은 파트에 과도한 패딩을 주는 일을 줄인다.
NPC 체력·선택 표시를 Overlay로 옮겨 모델 배치 중간에 불필요하게 끊기지 않게 했다.
F9 비교는 기존 2D 배치에 적용하며 모델 배치는 별도의 경로다.

## 스킨·애니메이션

- 스킨의 joint 인덱스, inverseBindMatrices 및 모든 부모 노드를 보존한다.
- JOINTS_0/WEIGHTS_0와 JOINTS_1/WEIGHTS_1, 정점당 최대 8개 영향을 지원한다.
- float/정규화 정수 accessor, stride, sparse accessor를 펼쳐 읽고 웨이트 합을 정규화한다.
- 본 행렬은 `jointGlobal * inverseBind`다. 이 결과가 glTF 장면 좌표이므로 스킨 메시 노드의 global을 다시 곱하지 않는다.
- rigid mesh는 자신의 node global을 사용한다. 본 밑의 일반 노드도 계층을 따라 움직인다.
- translation / rotation / scale 채널, STEP / LINEAR / CUBICSPLINE, 반복·일회 재생과 속도를 지원한다.
- 회전 LINEAR는 최단 경로 quaternion slerp, CUBICSPLINE은 시간 간격을 곱한 Hermite와 quaternion 정규화를 사용한다.
- 본당 최대 1,024개 joint이며 GPU 텍스처 버퍼 한도도 검사한다.

`ModelAnimator::Bind/Play/Update/Pose`는 자산과 개별 재생 상태를 분리한다.
`GltfModelActor`는 SceneGraph에 일반 모델이나 완성된 스켈레탈 캐릭터를 배치하기 위한 Actor다.

```cpp
auto& actor = scene.Spawn<GltfModelActor>(0, renderer, "New creature", "MOB_Boar_01", ActorPosition{4, 3});
actor.elevation = 6;
actor.modelScale = 0.5f;
actor.Play("walk");
```

해당 카탈로그 ID가 존재해야 한다. `GltfModelActor`의 phase는 Enemy이므로 기존 월드 업데이트에서 함께 갱신된다.
별도 장면에서 사용하면 그 장면의 Enemy phase를 갱신해야 한다.

기존 NPC는 `idle / walk / attack`을 행동에 따라 고르고 클립 전환 때 재생 시간을 초기화한다.
클립 이름은 대소문자를 구분하지 않는다. 요청한 클립이 없으면 idle, idle도 없으면 bind pose를 쓴다.
현재 키트에는 클립이 없으므로 포즈를 임의로 만들어내지 않는다.
애니메이션 전환 블렌딩·IK·물리 본·root motion 추출·모프 타깃·별도 파일 간 리그 리타기팅은 구현 범위 밖이다.
NPC 이동은 게임 로직이 담당하므로 이동 클립은 제자리 동작으로 내보낸다.

## 지원 범위와 오류

현재 렌더링 프로필은 삼각형, 단색 재질, OPAQUE/MASK다.
텍스처, BLEND 투명 정렬, Draco, 모프 타깃, 미지원 필수 extension은 명시적 오류로 처리한다.
UV·metallic/roughness 텍스처를 조용히 무시해서 잘못된 모델을 표시하지 않는다.
최대 파일 512MiB, accessor 최대 2백만 요소, 노드 16,384개, mesh 4,096개를 검사한다.
손상된 참조, 잘못된 인덱스, 비유한 수, 시간 순서, joint 범위, 팔레트·필수 슬롯·중복 키도 검사한다.

향후 모델링 쪽에서 따라야 할 규약은 [ASSET_AUTHORING_CONTRACT.md](ASSET_AUTHORING_CONTRACT.md)에 있다.

## 분석과 확인 범위

events.log:

- asset_catalog: 선택된 폴더, 자산·프리셋 수.
- asset_loaded: 자산 ID, 정점 수, 스킨·클립 수, import_ms.
- asset_clip: 이름·길이·채널 수.
- asset_failed: 파일 경로와 거절 이유. 재시도는 F8.
- model_gpu_cache: 추가/전체 캐시 정점 수.

모델 draw도 FrameProfiler의 실제 glDraw 래퍼를 통과한다.
기존 drawcalls, instances, useful/submitted vertices, upload_bytes와 CPU flush 시간에 포함된다.
기하는 최초 GPU 등록 또는 F8 후에 업로드하고, 이후 인스턴스와 pose 팔레트만 업로드한다.
인접한 2D/3D 표현이 자주 교차하면 배치 경계가 늘어날 수 있으므로 실제 CSV로 비교한다.

정적 파일 검사 결과는 `reports/ASSET_IMPORT_SOURCE_REPORT.json`에 기록했다.
확인 당시 58파일·138 primitive·12,170삼각형, 프리셋 210개, skin 0·clip 0이었다.
이는 C++ 로더 실행 결과가 아니다. 빌드·셰이더 컴파일·렌더링·실제 리그의 변형/재생은 실행 확인하지 않았다.

사용자 확인 순서: 시작 콘솔의 root 및 오류 확인 → NPC/집/나무 표시 → F8 수정 반영 →
스킨 파일 추가 후 bind pose와 walk 변형 → NPC 이주 후 같은 외형 유지 → HDR/Bloom → drawcall/업로드 비용 비교.

구현 기준은 [Khronos glTF 2.0 명세](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html)와
[cgltf 공식 저장소](https://github.com/jkuhlmann/cgltf)다.

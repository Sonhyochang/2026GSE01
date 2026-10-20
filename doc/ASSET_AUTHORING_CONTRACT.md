# Codex 모델링 작업과 게임 로더 사이의 규약

2026-10-20. 기존 `art/lowpoly_kit_v1/README.md`의 규격을 런타임에 연결하기 위한 문서다.
미술 작업을 이어가는 Codex에서도 이 문서를 함께 참고한다.

## 파일과 식별자

1. `.blend` 원본은 보존하고 런타임용 glTF 2.0 GLB를 `meshes`에 내보낸다.
2. `asset_catalog.json`의 assets에 고유 mesh ID, slot, 양의 index, 상대 file 경로를 추가한다.
3. 기존 슬롯 인덱스를 재배치하지 않는다. 0은 미착용이고 신규 항목은 뒤에 추가한다.
4. 파일명 접미사와 Blender 오브젝트 순서는 식별자로 사용하지 않는다.
5. 현재 required_slots, slot_order, 팔레트, compatibility 규칙을 유지한다.
6. NPC 프리셋은 appearance_key, 원본 전체 이름, parts, palette_index, skin_index를 유지한다.
7. 새 몹은 임의의 새 슬롯/인덱스로 카탈로그에 등록할 수 있다. 필요하면 runtime_bindings로 boar/spirit 역할에 연결한다.

폴더의 파일만 추가하고 카탈로그에 등록하지 않은 자산은 자동으로 배치되지 않는다.
원본의 runtime_integration/rigged/animated 표시는 제작 당시 상태 기록이며 게임 로더는 실제 GLB 데이터를 읽는다.

## 좌표와 모듈

- Blender +Z 위/-Y 정면, GLB +Y 위/+Z 정면. 내보내기에서 변환하고 수동 축 변환을 중복하지 않는다.
- 발밑 중앙 원점, 동일한 조립 좌표와 캐릭터 높이 3 규약을 유지한다.
- 머리 파트의 원점도 발밑이다. 원점을 관절 피벗으로 옮기지 않는다.
- 모델의 world 배율은 게임에서 적용한다. 미터 기준과 normalized character height를 혼동하지 않는다.
- 외형 변경으로 기존 집·나무·마을 충돌을 바꾸려면 별도 충돌 규약도 함께 변경한다.

## 스켈레탈 내보내기

- 실제 armature, JOINTS/WEIGHTS, inverse bind matrices를 포함해 내보낸다.
- 본 인덱스는 GLB의 skin.joints 내부 순서다. 카탈로그 파트 인덱스와 별개다.
- 정점당 최대 8개 가중치, skin당 1,024개 본을 지원한다. 일반적인 4개 영향 제한을 권장한다.
- 비정규화/0합 웨이트, 존재하지 않는 본 참조를 남기지 않는다.
- 본 계층과 bind pose를 포함하고, 애니메이션되는 노드는 TRS로 내보낸다.
- 회전은 quaternion, 시간은 초다. 키 시간은 0 이상이며 엄격히 증가해야 한다.
- idle, walk, attack 이름을 사용하면 기존 NPC 행동과 연결된다. 이름의 대소문자는 구분하지 않는다.
- 이동은 제자리 클립으로 내보낸다. root motion의 물리 이동 추출은 없다.
- 단일 GLB에 스킨·리그·클립을 포함한다. 별도 animation-only 파일의 리타기팅은 지원하지 않는다.
- 모듈별로 내보내는 경우 각 GLB가 사용 중인 리그와 클립을 포함해야 한다. 파트 간 bind pose·리그 공간·클립 길이·시작 시각을 일치시킨다.
- 무기/장신구는 한 본에 가중치를 주거나 내보낸 본 아래의 rigid node로 연결한다.
- 새 리그가 들어오면 먼저 전체 캐릭터 GLB 하나로 bind pose와 walk를 확인한 뒤 모듈 조립을 확인한다.

## 재질 프로필

- 현재는 단색 재질. MAT_Cloth와 MAT_Skin 이름을 유지하면 인스턴스별 색상 교체가 동작한다.
- glTF 및 JSON 팔레트 RGB는 linear다. 재질별 primitive는 하나의 파트에 여러 개 있어도 된다.
- 발광은 emissiveFactor/KHR_materials_emissive_strength를 사용한다.
- 삼각형으로 내보내고 OPAQUE 또는 MASK를 사용한다.
- UV 속성이 있어도 무방하지만 텍스처를 사용하는 재질은 아직 거절한다.
- BLEND, Draco, 모프 타깃, 미지원 필수 확장은 로더 변경과 함께 도입한다.

내보내기를 마치고 게임에서 F8을 누르면 수정 파일을 다시 읽는다.
현재 로더 코드·API·분석 항목은 [ASSET_LOADING.md](ASSET_LOADING.md)에 정리되어 있다.

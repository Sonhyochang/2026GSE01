# 삼국시대 로우폴리 모델 키트 v1

이 폴더는 모델링 산출물 전용입니다. 게임 소스, 빌드, 로더 및 NPC 저장 기능은 수정하지 않습니다.

## 산출물

- `SE_Lowpoly_Kit_v1.blend`: 편집 원본. 기존 기본 `Scene`은 보존했고 `SE_Lowpoly_Kit_v1` 장면에 제작했습니다.
- `meshes/*.glb`: NPC 파트 31개와 환경 에셋 27개, 총 58개. 파일 하나에 해당 에셋만 들어 있습니다.
- `npc_examples.glb`: 파트가 분리된 14명 조합 예시. 루트 노드의 extras에 파트별 인덱스가 있습니다.
- `asset_catalog.json`: 메시 이름, 슬롯별 인덱스, 파일, 삼각형 수, 경계, 재질, 좌표 규격, 호환 제한.
- `npc_appearance_presets.json`: 현재 소스의 7개 마을·210명에 대한 외형 조합 제안. 메시를 210벌 복제하지 않습니다.
- `preview_npc.png`, `preview_village.png`: 직접 렌더링한 외형 확인 이미지.
- `validation_report.json`: 메시·인덱스·파일 검증 결과.

## 미술 방향

한국 삼국시대를 바탕으로 한 가상 세계의 첫 모델 키트입니다. 먹빛 머리, 색이 바랜 옷감, 가죽과 철제 판갑, 흙벽과 목재, 회청색 지붕, 소나무와 바위에 황토빛 꽃과 등불을 더했습니다. 특정 왕국·연대·유적의 고증 복원물은 아닙니다. 실제 연대가 정해지면 복식과 건축 디테일을 추가 검토해야 합니다.

기획서의 암울함과 작은 희망을 색과 형태에 반영했습니다. 디자인 참고 자료: [국립중앙박물관 백제실](https://www.museum.go.kr/MUSEUM/contents/M0201030600.do?showHallId=760&showroomCode=DM0006), [국립부여박물관 백제금동대향로](https://buyeo.museum.go.kr/rprsPsn/view.do?key=2302150017&rprsPsnCmdtyMngSn=2001010001). 박물관의 사진·모델·텍스처는 사용하지 않았습니다.

## NPC 파트 규격

| 슬롯 | 개수 | 인덱스 순서 |
|---|---:|---|
| body | 2 | Male, Female — 목·팔·손의 노출 피부, 체형 너비 차이 |
| head | 1 | Neutral |
| face | 3 | Calm, Stern, Kind |
| hair | 5 | Short, Long, Topknot, Ponytail, Braided |
| torso | 6 | WrapTunic, Archer, Lamellar, MonkRobe, MerchantCoat, Courier |
| legs | 3 | LoosePants, WrappedPants, ArmoredPants |
| feet | 2 | StrawShoes, LeatherBoots |
| headwear | 2 | StrawHat, Helmet |
| back | 3 | Quiver, TradePack, CourierSatchel |
| weapon | 4 | Bow, Sword, Spear, Staff |

기본 비율은 발바닥 Z=0, 정수리 Z=3, 머리 Z=2~3인 3등신입니다. 머리카락과 모자는 이 높이를 넘을 수 있습니다. 제작 단위는 1 Blender unit=1m이나, 캐릭터는 조립 편의를 위해 높이 3단위로 정규화했습니다. 게임의 타일·키 규격에 맞춘 최종 배율은 적용 작업에서 결정하세요.

모든 NPC 파트는 **발밑 중앙 원점 (0,0,0)**과 같은 조립 좌표를 사용합니다. 원점에 동일한 루트 변환으로 배치하면 조립됩니다. 머리 파트 원점도 머리 중심이 아닌 발밑입니다. 리깅할 때는 이 원점을 관절 피벗으로 오해하지 마세요. 의복 아래 보이지 않는 나체 메시를 따로 만들지 않아 중복 면을 줄였습니다. 성별과 의복·직업 장비는 독립 선택입니다.

Blender는 +Z 위, -Y 정면, +X 오른쪽입니다. GLB는 exporter가 +Y 위, +Z 정면, +X 오른쪽으로 변환합니다. JSON 경계값은 Blender 좌표입니다. 스케일·회전은 메시 데이터에 적용했습니다. 환경 모델도 지면 중앙 원점을 사용합니다.

인덱스는 **슬롯 내부에서 1부터 시작**하며 `0`은 미착용입니다. `body=1`과 `hair=1`은 서로 다른 슬롯의 값입니다. 필수 슬롯은 body/head/face/torso/legs/feet이고 hair/headwear/back/weapon은 선택입니다. 파일명 끝의 `_01`은 자산 변형 이름이므로 인덱스로 해석하지 말고 카탈로그를 사용하세요. Blender 오브젝트 순서나 glTF mesh 배열 순번 역시 파트 인덱스가 아닙니다. 앞으로 기존 인덱스를 재배치하지 않고 새 항목을 뒤에 추가하세요.

옷감 7색과 피부 3색은 공통 메시의 재질 교체로 구별합니다. `MAT_Cloth`를 palette_index의 옷감 재질로, `MAT_Skin`을 skin_index의 피부 재질로 교체합니다. 색상 값은 linear RGB입니다. GLB 개별 파트에는 기본색이 있고 조합 예시 GLB와 Blender 예시에는 각 인물의 재질을 적용했습니다. 재질별 glTF primitive가 여러 개여도 파트 하나로 취급해야 합니다. 재질 수가 있으므로 메시 수와 실제 드로콜 수는 같지 않습니다.

호환 제한: 투구는 hair=0, 삿갓은 hair=0 또는 1, 화살통은 hair=2/4와 함께 사용하지 않습니다. 210개 프리셋은 이 규칙을 통과했습니다. 모든 가능한 조합과 애니메이션 중 충돌까지 검증한 것은 아닙니다.

## NPC별 정보와 다른 작업의 연결 지점

현재 소스 `LivingWorld.cpp`의 성·이름·직업 순서와 `LivingWorldSettlements.cpp`의 마을 ID를 읽어 210개 프리셋을 작성했습니다. 기존 문서의 72명 명단과는 차이가 있으므로 현재 소스 기준을 사용했습니다. 성별·외모가 확정되지 않은 인물의 조합은 미술 제안이며 설정 확정이 아닙니다.

각 프리셋은 appearance_key, village_id, resident_slot, name, job, parts, palette_index, skin_index를 포함합니다. `appearance_key`는 예를 들어 `solnae:00`인 제작용 식별자입니다. 실행 중 Actor ID가 아니므로 `actor_id`는 null입니다. 적용 작업에서 실제 NPC에 연결해 저장해야 합니다. 생성 순서가 바뀌면 village_id/resident_slot 및 전체 이름을 다시 확인하세요. 전승자·신규 NPC는 별도 외형 선택과 저장 구현이 필요합니다.

Blender에서 대표 14명과 마을 미리보기 7명은 각각의 Empty 루트에 `body_index`, `hair_index` 등 10개 슬롯의 인덱스를 가지고 있습니다. 전체 210명분은 JSON으로 제공하고 오브젝트는 불필요하게 복제하지 않았습니다. 예시 캐릭터들은 원본 Mesh datablock을 공유합니다. 게임에서도 메시를 캐시하고 NPC별로 인덱스와 재질 선택값만 보관하는 구성을 권장합니다.

## 환경 구성

건축 7종: 초가집, 기와집, 법당, 산문, 시장 가판대, 목탑, 전쟁 폐허.
자연 13종: 나무 4, 바위 군집 3, 풀·마른풀·갈대·야생화 4, 관목 2.
소품 6종: 울타리, 다리, 석등, 우물, 상자, 저장 항아리.
지면 패치 1종. 건물은 에셋별 한 메시로 묶었고 NPC처럼 개별 건축 부재 교체용으로 나누지는 않았습니다.

Blender의 `01_MASTER_PARTS`, `02_ENVIRONMENT_ASSETS` 원본 오브젝트는 겹침을 피하려고 숨겼습니다. 편집하려면 Outliner에서 해당 오브젝트의 숨김을 해제하고 단독 보기로 확인하세요. `03_NPC_LINEUP`은 14명 예시, `05_VILLAGE_PREVIEW`는 배치 예시입니다. 라인업은 기본적으로 컬렉션을 숨겼으며 확인할 때 켜고 마을 컬렉션을 끄세요. `04_PRESENTATION_ONLY`의 바닥·길·조명·카메라는 확인용이며 개별 에셋 내보내기에서 제외했습니다. 프리뷰 배치는 실제 게임 레벨 데이터가 아닙니다.

## 완료 범위와 검증

정적 모델, 공통 재질, 명명, 개별 GLB, 조합 데이터, 대표 조합 렌더 확인을 완료했습니다. NPC 조합은 666~1,450삼각형이며 210개의 파트·옷감색·피부색 조합은 모두 다릅니다. 모든 인물이 모든 시점에서 즉시 구분된다는 보장은 아니므로 실제 게임 화면에서 선택 표시와 이름 표시도 검토하세요.

유한 좌표, 면적 0 삼각형, 원점·변환, 파트 참조, 조합 호환 규칙을 검사했습니다. GLB 구조·extras·삼각형 수도 확인합니다. 리깅, 스키닝, 관절 피벗 분할, 애니메이션, UV 텍스처 제작, LOD, 충돌 메시, 게임 임포터·인스턴싱·NPC 저장 연결과 실제 게임 성능 검증은 포함하지 않았습니다. 기본 단색 재질을 사용하므로 UV 텍스처는 필요하지 않습니다. 게임 소스 수정·빌드·게임 실행은 수행하지 않았습니다.

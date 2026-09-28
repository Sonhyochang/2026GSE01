# 오픈월드 NPC Weight 시스템 명세서

## 1. 문서 목적

이 문서는 삼국시대풍 오픈월드 RPG 프로토타입에서 사용되는 **NPC 자율 행동 시스템**을 정의한다.

NPC는 단순히 정해진 위치에서 반복 행동하지 않는다. 각 NPC는 고유한 **Weight(가중치)** 와 현재 상태를 가지며, 실시간으로 주변 환경과 자신의 욕구를 평가하여 다음 행동을 선택한다.

핵심 목표는 다음과 같다.

- 마을을 NPC들의 주요 거점으로 사용한다.
- NPC는 사냥, 약탈, 거래, 휴식, 이동, 수행 등의 행동을 스스로 선택한다.
- NPC는 자신의 체력, 자산, 장비, 생존 가능성을 높이려 한다.
- 일부 NPC는 돈이나 전투력보다 **깨달음/신앙/수행**을 우선한다.
- PK가 가능하며, 약탈 성향이 높은 NPC는 다른 NPC를 공격하고 재산을 빼앗을 수 있다.
- NPC 간 거래와 경제 활동이 마을에서 실시간으로 발생한다.
- 모든 NPC의 상태는 월드가 실행되는 동안 계속 갱신된다.
- 플레이어의 행동도 NPC의 Weight와 관계도에 영향을 준다.

---

# 2. 월드 구조

## 2.1 기본 맵

프로토타입 맵은 현재 제작 중인 맵과 비슷한 규모를 유지한다.

권장 구조:

```text
[산악 / 사냥터]
       |
       |
[숲] - [마을] - [폐전장]
       |
       |
    [월명사]
       |
    [광산/동굴]
```

월드의 중심은 **마을**이며, NPC들의 생활과 경제 활동이 가장 많이 발생한다.

월명사는 깨달음, 수행, 치료, 종교 활동을 담당하는 특수 거점이다.

---

## 2.2 주요 지역

### 마을

NPC들의 기본 생활 거점.

가능 행동:

- 거래
- 식사
- 휴식
- 치료
- 정보 교환
- 장비 구매
- 아이템 판매
- 용병 고용
- 도둑질
- PK
- 경비 호출
- 직업별 업무 수행

---

### 숲 / 사냥터

사냥꾼과 약탈자가 자주 이동하는 지역.

가능 행동:

- 동물 사냥
- 약초 채집
- 전리품 획득
- 매복
- NPC 습격
- 플레이어 습격

---

### 폐전장

위험도가 높은 지역.

가능 행동:

- 장비 파밍
- 시체 수색
- 원혼/몬스터 사냥
- 약탈자 출현
- 희귀 아이템 획득

---

### 월명사

깨달음과 정신적인 성장을 위한 거점.

가능 행동:

- 수행
- 명상
- 체력 회복
- 신앙 증가
- 깨달음 증가
- NPC 성향 변화
- 공격성 감소
- 특별 퀘스트 발생

---

# 3. NPC 기본 데이터

모든 NPC는 아래 기본 상태값을 가진다.

```yaml
NPCState:
  id:
  name:
  job:
  faction:

  hp:
  max_hp:

  stamina:

  money:
  food:
  inventory_value:

  enlightenment:
  faith:

  current_position:
  home_position:

  current_target:
  current_action:

  alive:

  relationship:
  crime_level:
  wanted_level:
```

---

# 4. NPC Weight 구조

모든 Weight 값은 기본적으로 **0 ~ 100** 범위를 사용한다.

높을수록 해당 행동이나 가치관을 중요하게 생각한다.

---

## 4.1 핵심 Weight

| Weight | 의미 |
|---|---|
| Survival | 생존을 얼마나 중요하게 생각하는가 |
| Wealth | 돈과 자산을 얼마나 중요하게 생각하는가 |
| Aggression | 전투를 얼마나 쉽게 선택하는가 |
| Plunder | 약탈을 얼마나 선호하는가 |
| Trade | 거래를 얼마나 선호하는가 |
| Hunt | 사냥을 얼마나 선호하는가 |
| Exploration | 탐험을 얼마나 선호하는가 |
| Enlightenment | 수행과 깨달음을 얼마나 중요하게 생각하는가 |
| Faith | 절과 종교적 행동을 얼마나 중요하게 생각하는가 |
| Loyalty | 자신의 세력과 동료를 얼마나 중요하게 생각하는가 |
| Fear | 위험을 얼마나 두려워하는가 |
| Greed | 재산에 대한 욕망 |
| Mercy | 적을 살려주려는 성향 |
| Social | 다른 NPC와 교류하려는 성향 |
| Crime | 범죄 행동에 대한 거부감이 얼마나 낮은가 |

---

# 5. NPC 직업

프로토타입에서는 다음 직업을 기본으로 사용한다.

---

## 5.1 사냥꾼

주요 목표:

- 동물 사냥
- 고기와 가죽 획득
- 마을에서 판매
- 장비 강화
- 생존

기본 Weight:

```yaml
Hunter:
  Survival: 80
  Wealth: 60
  Aggression: 45
  Plunder: 15
  Trade: 55
  Hunt: 95
  Exploration: 70
  Enlightenment: 20
  Faith: 20
  Loyalty: 40
  Fear: 35
  Greed: 45
  Mercy: 45
  Social: 40
  Crime: 15
```

대표 행동:

```text
마을 -> 사냥터 이동
-> 동물 탐색
-> 사냥
-> 전리품 획득
-> 마을 복귀
-> 전리품 판매
-> 장비/음식 구매
-> 다시 사냥
```

---

## 5.2 약탈자

주요 목표:

- 다른 NPC 공격
- 돈과 아이템 약탈
- 약한 대상 우선 공격
- 경비 회피
- 재산 축적

기본 Weight:

```yaml
Raider:
  Survival: 65
  Wealth: 90
  Aggression: 85
  Plunder: 100
  Trade: 20
  Hunt: 30
  Exploration: 60
  Enlightenment: 5
  Faith: 5
  Loyalty: 30
  Fear: 25
  Greed: 95
  Mercy: 5
  Social: 15
  Crime: 100
```

대표 행동:

```text
약한 NPC 탐색
-> 주변 경비 확인
-> 공격 가능성 계산
-> PK
-> 아이템 약탈
-> 위험 증가 시 도주
-> 은신처 이동
```

---

## 5.3 상인

주요 목표:

- 물건 구매
- 물건 판매
- 시세 차익 획득
- 자산 축적
- 위험 회피

기본 Weight:

```yaml
Merchant:
  Survival: 90
  Wealth: 100
  Aggression: 10
  Plunder: 5
  Trade: 100
  Hunt: 5
  Exploration: 40
  Enlightenment: 15
  Faith: 25
  Loyalty: 35
  Fear: 75
  Greed: 85
  Mercy: 40
  Social: 90
  Crime: 10
```

대표 행동:

```text
시장 방문
-> 가격 확인
-> 저가 아이템 구매
-> 다른 NPC와 거래
-> 고가 판매
-> 자산 증가
```

---

## 5.4 수행자 / 승려

주요 목표:

- 수행
- 깨달음 획득
- 월명사 보호
- 전투 최소화
- NPC 치료

기본 Weight:

```yaml
Monk:
  Survival: 55
  Wealth: 5
  Aggression: 10
  Plunder: 0
  Trade: 15
  Hunt: 5
  Exploration: 35
  Enlightenment: 100
  Faith: 100
  Loyalty: 60
  Fear: 25
  Greed: 0
  Mercy: 100
  Social: 55
  Crime: 0
```

대표 행동:

```text
월명사 이동
-> 수행
-> 명상
-> 치료
-> 깨달음 증가
-> 위험 발생 시 피난민 보호
```

---

## 5.5 경비병

주요 목표:

- 마을 보호
- 범죄자 공격
- 약탈자 추적
- 주민 보호

기본 Weight:

```yaml
Guard:
  Survival: 65
  Wealth: 25
  Aggression: 70
  Plunder: 0
  Trade: 15
  Hunt: 10
  Exploration: 30
  Enlightenment: 15
  Faith: 30
  Loyalty: 100
  Fear: 20
  Greed: 10
  Mercy: 35
  Social: 30
  Crime: 0
```

---

# 6. NPC 목표

NPC는 하나의 고정 목표가 아니라 여러 목표를 동시에 평가한다.

대표 목표:

```text
Survive
IncreaseWealth
IncreaseHealth
IncreaseEquipment
GainFood
Trade
Hunt
Plunder
KillTarget
Escape
Rest
Heal
Explore
Meditate
GainEnlightenment
ProtectVillage
ProtectAlly
```

---

# 7. 행동 결정 방식

각 행동은 매 Decision Update마다 점수를 계산한다.

기본 공식:

```text
ActionScore =
BaseWeight
+ NeedModifier
+ EnvironmentModifier
+ PersonalityModifier
+ RelationshipModifier
+ RandomModifier
```

---

## 7.1 예시: 사냥

```text
HuntScore =
Hunt Weight
+ 배고픔
+ 돈 부족
+ 주변 동물 수
- 체력 부족
- 주변 위험도
```

예:

```text
Hunt = 80
배고픔 = +20
돈 부족 = +10
주변 동물 = +15
HP 30% = -40

최종 HuntScore = 85
```

---

## 7.2 예시: 약탈

```text
PlunderScore =
Plunder Weight
+ Greed
+ TargetWealth
+ TargetWeakness
- GuardRisk
- Fear
- InjuryRisk
```

예:

```text
Plunder = 90
Greed = +25
TargetWealth = +20
TargetWeakness = +15
GuardRisk = -30
Fear = -10

최종 = 110
```

임계값 80을 넘으면 약탈 행동 가능.

---

# 8. PK 시스템

NPC와 플레이어 모두 PK가 가능하다.

NPC는 다음 조건을 평가한다.

```text
PKScore =
Aggression
+ Plunder
+ Greed
+ EnemyRelationship
+ TargetWealth
+ TargetWeakness
- Fear
- GuardRisk
- AllyRisk
- Mercy
```

---

## 8.1 PK 판단 예시

약탈자:

```text
Aggression = 85
Plunder = 100
Greed = 95

Target HP = 30%
Target Money = 500
Guard nearby = false
```

결과:

```text
PKScore = 매우 높음
-> 공격
```

반대로 마을 안:

```text
Guard nearby = true
Guard count = 4
```

GuardRisk가 크게 증가.

```text
PKScore 감소
-> 공격 포기
-> 대상 추적
-> 마을 밖에서 공격 시도
```

---

# 9. 약탈 시스템

NPC가 죽으면 일정 비율의 재산을 드롭한다.

예시:

```yaml
DeathDrop:
  Money: 30~70%
  Food: 50%
  TradeGoods: 50~100%
  Equipment: 0~1
```

약탈자는 이를 획득하여 자신의 자산을 증가시킨다.

```text
약탈 성공
-> money 증가
-> inventory_value 증가
-> Wealth Goal 만족도 증가
```

하지만 범죄 지수가 상승한다.

```text
CrimeLevel += 20
WantedLevel += 10
```

---

# 10. 범죄와 경비

마을 내부에서 범죄가 발생하면 주변 NPC가 사건을 인지할 수 있다.

```text
Witness -> Guard에게 신고
```

경비는 WantedLevel이 높은 NPC를 공격하거나 체포한다.

```text
WantedLevel < 20
-> 경고

WantedLevel 20~50
-> 추적

WantedLevel > 50
-> 즉시 공격
```

---

# 11. 거래 시스템

마을에서는 NPC 간 실시간 거래가 가능하다.

아이템은 기본 가격을 가진다.

```yaml
Meat:
  BasePrice: 10

Hide:
  BasePrice: 20

Herb:
  BasePrice: 15

Weapon:
  BasePrice: 100
```

시장 상황에 따라 가격 변동.

```text
FinalPrice =
BasePrice
* SupplyModifier
* DemandModifier
```

예:

고기 부족:

```text
BasePrice = 10
Demand = 1.5

Price = 15
```

---

# 12. 직업별 경제 루프

## 사냥꾼

```text
사냥
-> 고기 획득
-> 마을 복귀
-> 상인에게 판매
-> 돈 획득
-> 장비 구매
-> 사냥 능력 증가
```

---

## 상인

```text
사냥꾼에게 고기 구매
-> 시장에서 판매
-> 이익 획득
-> 자산 증가
```

---

## 약탈자

```text
상인 탐색
-> 마을 밖 추적
-> PK
-> 재산 약탈
-> 자산 증가
```

---

## 경비병

```text
범죄 발생 감지
-> 약탈자 추적
-> 전투
-> 마을 안정도 상승
```

이 구조를 통해 NPC만으로 작은 경제 생태계가 만들어진다.

---

# 13. 깨달음 시스템

일부 NPC는 Wealth보다 Enlightenment를 중요하게 생각한다.

깨달음 획득 방법:

```text
명상
월명사 방문
승려와 대화
전투 회피
다른 NPC 치료
타인에게 음식 제공
퀘스트 수행
```

깨달음 수치 예:

```text
0 ~ 20   일반인
20 ~ 50  수행자
50 ~ 80  고행자
80 ~ 100 깨달은 자
```

깨달음이 증가하면 일부 Weight가 변화한다.

예:

```text
Greed -= Enlightenment * 0.2
Aggression -= Enlightenment * 0.15
Mercy += Enlightenment * 0.3
Plunder -= Enlightenment * 0.4
```

---

# 14. 실시간 NPC 상태 업데이트

NPC는 월드가 실행되는 동안 계속 상태가 갱신된다.

권장 Update Layer:

---

## 14.1 Perception Update

주기:

```text
0.25 ~ 0.5초
```

업데이트:

```text
주변 NPC
주변 적
주변 동물
아이템
위험
PK
경비
```

---

## 14.2 Decision Update

주기:

```text
1 ~ 3초
```

행동 Weight를 다시 계산한다.

```text
HuntScore
TradeScore
PlunderScore
RestScore
EscapeScore
MeditationScore
```

가장 높은 행동 선택.

---

## 14.3 Need Update

주기:

```text
5초
```

업데이트:

```text
배고픔 증가
체력 회복
피로 증가
돈 필요도
식량 필요도
```

---

## 14.4 Economy Update

주기:

```text
10 ~ 30초
```

업데이트:

```text
시장 가격
물품 공급
물품 수요
NPC 거래
```

---

## 14.5 World Update

주기:

```text
60초
```

업데이트:

```text
마을 안정도
몬스터 리스폰
동물 개체수
상인 물품 보충
범죄자 상태
```

---

# 15. NPC 행동 우선순위 예시

NPC가 다음 상태라고 가정한다.

```yaml
Job: Hunter

HP: 30%
Food: 0
Money: 10

Nearby:
  Animal: true
  Enemy: false
  VillageDistance: 100
```

행동 점수:

```text
Hunt = 70
Trade = 20
Rest = 80
Heal = 95
Explore = 20
```

결과:

```text
Heal 선택
-> 마을 이동
```

치료 후:

```text
HP = 100%
```

다시 행동 계산:

```text
Hunt = 100
Trade = 20
Rest = 10
```

결과:

```text
사냥터 이동
```

---

# 16. NPC 예시 데이터

프로토타입 시작 NPC 12명을 기준으로 한다.

| NPC | 직업 | Survival | Wealth | Aggression | Plunder | Trade | Hunt | Enlightenment | Greed | Mercy |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 도윤 | 사냥꾼 | 85 | 55 | 45 | 10 | 40 | 95 | 15 | 35 | 45 |
| 세린 | 사냥꾼 | 75 | 65 | 55 | 20 | 45 | 90 | 10 | 50 | 35 |
| 무진 | 약탈자 | 65 | 95 | 90 | 100 | 15 | 25 | 0 | 100 | 0 |
| 백호 | 약탈자 | 80 | 80 | 75 | 90 | 20 | 40 | 5 | 80 | 10 |
| 연화 | 상인 | 85 | 100 | 10 | 5 | 100 | 5 | 15 | 85 | 40 |
| 하진 | 상인 | 90 | 85 | 5 | 0 | 95 | 0 | 25 | 60 | 60 |
| 법운 | 승려 | 60 | 5 | 5 | 0 | 10 | 5 | 100 | 0 | 100 |
| 도현 | 수행자 | 65 | 15 | 15 | 0 | 20 | 10 | 90 | 5 | 90 |
| 유신 | 경비병 | 70 | 20 | 80 | 0 | 10 | 10 | 15 | 10 | 30 |
| 준서 | 경비병 | 80 | 25 | 65 | 0 | 10 | 10 | 20 | 10 | 50 |
| 시우 | 무직 | 75 | 60 | 30 | 15 | 50 | 35 | 35 | 55 | 45 |
| 아라 | 무직 | 65 | 40 | 20 | 5 | 55 | 20 | 70 | 25 | 75 |

---

# 17. NPC별 행동 예상

## 도윤

높은 Hunt Weight.

```text
사냥 -> 판매 -> 장비 구매
```

생존 능력을 증가시키는 방향으로 성장.

---

## 무진

Plunder 100.

```text
약한 NPC 탐색
-> PK
-> 재산 획득
```

돈이 많아질수록 더 좋은 장비를 구매하거나 약탈한다.

---

## 연화

Trade 100 / Wealth 100.

```text
시장 조사
-> 물품 구매
-> 판매
-> 자산 증가
```

PK는 거의 하지 않는다.

---

## 법운

Enlightenment 100.

```text
월명사 수행
-> NPC 치료
-> 전투 중재
-> 깨달음 증가
```

돈에는 거의 관심이 없다.

---

# 18. NPC 성장

NPC 역시 플레이어처럼 성장한다.

성장 요소:

```text
HP
공격력
방어력
돈
장비
직업 숙련도
깨달음
평판
범죄도
```

사냥꾼 예:

```text
사냥 성공
-> HuntSkill +1
-> 돈 증가
-> 장비 구매
-> 더 강한 동물 사냥
```

약탈자 예:

```text
PK 성공
-> 돈 증가
-> 장비 강화
-> 더 강한 NPC 공격
```

---

# 19. 플레이어와 NPC 관계

NPC는 플레이어에 대한 Relationship 값을 가진다.

범위:

```text
-100 ~ 100
```

예:

```text
100  매우 우호
50   우호
0    중립
-50  적대
-100 즉시 공격
```

플레이어 행동에 따라 변화.

```text
NPC 치료 +20
거래 +5
선물 +10
공격 -40
PK 목격 -30
약탈 -50
동료 살해 -100
```

---

# 20. Weight 동적 변화

Weight는 완전히 고정되어 있지 않다.

게임 이벤트에 따라 변경될 수 있다.

예:

약탈당함:

```text
Fear +10
Aggression +10
Mercy -5
```

월명사에서 수행:

```text
Enlightenment +5
Mercy +3
Greed -2
Plunder -3
```

PK 성공:

```text
Aggression +5
Plunder +5
Crime +10
```

친구 사망:

```text
Aggression +15
Fear +10
```

---

# 21. 행동 선택 의사코드

```cpp
void NPC::UpdateDecision()
{
    float bestScore = -9999.0f;
    Action bestAction = Action::Idle;

    for (Action action : AvailableActions)
    {
        float score = CalculateActionScore(action);

        if (score > bestScore)
        {
            bestScore = score;
            bestAction = action;
        }
    }

    ChangeAction(bestAction);
}
```

---

# 22. 행동 점수 계산 예시

```cpp
float NPC::CalculatePlunderScore(Target* target)
{
    float score = Weight.Plunder;

    score += Weight.Greed * 0.5f;
    score += target->GetWealthScore();
    score += target->GetWeaknessScore();

    score -= Weight.Fear * 0.5f;
    score -= GetGuardRisk();
    score -= Weight.Mercy * 0.5f;

    return score;
}
```

---

# 23. NPC 월드 시뮬레이션 예시

게임 시작:

```text
08:00

사냥꾼 도윤
-> 숲 이동

상인 연화
-> 시장 이동

약탈자 무진
-> 숲 근처 매복

승려 법운
-> 월명사 수행
```

---

```text
09:00

도윤
-> 멧돼지 사냥 성공
-> 고기 획득
```

---

```text
09:10

무진
-> 도윤 발견

PKScore 계산

높음
-> 도윤 공격
```

---

```text
09:12

도윤 HP 20%

EscapeScore 증가

도윤
-> 마을 방향 도주
```

---

```text
09:13

무진
-> 도윤 처치

돈 +80
고기 +5
WantedLevel +20
```

---

```text
09:15

경비병 유신

범죄 정보 확인
-> 무진 추적
```

---

```text
09:20

무진
-> 경비병 발견

Fear + GuardRisk 증가

EscapeScore > FightScore

-> 숲으로 도주
```

이 모든 과정은 플레이어가 개입하지 않아도 발생한다.

---

# 24. 프로토타입 최소 구현 범위

첫 프로토타입에서는 전체 시스템을 한 번에 구현하지 않고 다음 기능만 우선 구현한다.

## Phase 1

```text
NPC 10~15명
마을 1개
숲 1개
월명사 1개
```

직업:

```text
사냥꾼
상인
약탈자
경비병
승려
```

행동:

```text
Idle
Move
Hunt
Trade
Attack
Plunder
Escape
Rest
Meditate
```

---

## Phase 2

추가:

```text
실시간 경제
범죄
Wanted
NPC 관계
NPC 성장
동적 Weight 변화
```

---

## Phase 3

추가:

```text
세력
대규모 전투
NPC 기억
NPC 장기 목표
NPC 직업 변경
마을 성장
```

---

# 25. 핵심 설계 원칙

이 프로토타입의 핵심은 NPC가 단순히 스폰된 적이나 상점 역할을 하는 것이 아니라 **각자 자신의 목표를 가지고 살아가는 것**이다.

NPC는 항상 다음 질문을 스스로 평가한다.

```text
지금 위험한가?

배고픈가?

돈이 필요한가?

누군가 나보다 약한가?

약탈할 가치가 있는가?

마을로 돌아가야 하는가?

거래하는 것이 더 이득인가?

사냥하는 것이 더 이득인가?

싸우는 것이 위험한가?

수행을 통해 깨달음을 얻고 싶은가?
```

그리고 이 질문에 대한 답을 각자의 Weight와 현재 상태를 이용해 계산한다.

따라서 같은 상황에서도 NPC마다 다른 행동이 발생한다.

```text
상인
-> 도망

사냥꾼
-> 방어

약탈자
-> 공격

승려
-> 전투 회피

경비병
-> 약탈자 추적
```

이 구조를 통해 플레이어가 개입하지 않아도 계속 변화하는 **자율적인 오픈월드 NPC 생태계**를 만드는 것을 목표로 한다.


---

# 26. 프로토타입 추가 조건 (2026-09-28)

이번 프로토타입에서는 사냥과 사회 시뮬레이션이 중단되지 않도록 다음 정책을 우선 적용한다.

- 몹은 사망 후 개체별 리젠 타이머를 사용한다. 멧돼지 5초, 원혼 7초를 기본값으로 한다.
- NPC는 사망 즉시 자기 거점에서 체력과 기력을 회복해 부활한다.
- NPC Actor를 삭제하고 새 NPC를 더하는 방식이 아니라 동일 개체를 복구한다. NPC 사망으로 인구가 줄거나 중복 생성되지 않는다.
- 부활 직후 5초 동안 보호해 거점에서 연속 사망하는 현상을 방지한다.
- 약탈은 유지한다. 사망 시 분리한 재산을 유품 Actor로 남기고, 회수 시 원본 재산을 비워 중복 획득을 막는다.
- 직업, 가중치, 숙련도, 깨달음, 관계는 부활 후에도 이어진다. 드롭한 재산과 장비는 복제하지 않는다.
- 플레이어의 죽음에서 전승 NPC가 생기는 기존 전승 규칙은 별개로 유지한다.

현재 구현 범위, 조작, 저장 정책과 소스 점검 내용은 `OPEN_WORLD_PROTOTYPE.md`를 참고한다.

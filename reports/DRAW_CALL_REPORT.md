# 렌더러 배치·메시 캐시·성능 분석 보고서

작성 기준: 2026-09-22 소스 변경. **빌드, 게임 실행, 성능 실측은 수행하지 않았다.**
아래 구현 설명과 계산 예시는 소스 분석이며, 개선 후 FPS나 draw call 실측값이 아니다.

## 1. 기존 관측값과 원인

사용자가 제공한 로그:

| 구간 | FPS | 평균 프레임 시간(ms) | draw call / frame | 집계 프레임 |
|---|---:|---:|---:|---:|
| 1 | 48.7 | 20.5 | 536 | 49 |
| 2 | 34.4 | 29.1 | 536 | 35 |
| 3 | 35.2 | 28.4 | 536 | 36 |
| 4 | 31.9 | 31.3 | 536 | 33 |
| 5 | 33.4 | 30.0 | 536 | 34 |

호출 수는 고정인데 FPS는 변한다. 드라이버 제출 비용 외에도 GPU 후처리, 글자 출력,
게임 업데이트, 창 스케줄링, SwapBuffers 대기 등의 영향을 분리해 측정해야 한다.
위 자료만으로 536회가 FPS 저하의 유일한 원인이라고 결론 내릴 수 없다.

기존 Renderer는 인접한 **동일 메시 종류**만 인스턴싱했다. 타일·지붕·그림자가 섞이면서
Quad → Triangle → Ellipse → Quad처럼 종류가 바뀔 때마다 별도 호출이 발생했다.
이미 인스턴싱은 사용했지만 메시 종류가 배치 경계였던 것이다.

기존 삼각형·사각형·20분할 타원은 초기화 시 한 번 생성해 GPU에서 재사용했다.
모든 정점 메시를 매 프레임 새로 만들고 있던 것은 아니다.
반면 SceneView::Ring은 매번 64개 선분의 sin/cos, 투영, 선 두께용 법선과 좌표를 다시 계산해
64개 Quad 인스턴스를 만들었다. 이번에 이 경로를 캐시 메시 1개 인스턴스로 교체했다.
일반 오브젝트의 위치·색·애니메이션을 계산하는 작업과 동적 인스턴스 업로드는 계속 필요하다.

## 2. 구현한 배치 방식

### 기본 모드: 순서를 유지하는 혼합 메시 인스턴싱

1. Actor/SceneGraph가 기존 painter 순서로 렌더 명령을 제출한다.
2. Renderer가 모서리 좌표, 색, 발광 강도, 메시 범위, 선 두께를 큐에 쌓는다.
3. Triangle/Quad/Ellipse를 하나의 연속 배치로 모은다.
4. 배치 안에서 가장 큰 메시의 정점 수(3/6/60)를 공통 제출 수로 사용한다.
5. 각 인스턴스는 GPU 메시 아틀라스에서 자기 정점을 읽는다.
6. 짧은 메시의 남은 정점은 마지막 정점으로 모아 면적 0인 삼각형으로 처리한다.
7. 배치마다 실제 glDrawArraysInstanced를 한 번 호출한다.

예: Quad → Ellipse → Triangle → Quad는 기존 4회에서 새 방식 1회로 합칠 수 있다.
이 예에서 유효 정점은 75개, 제출 정점은 240개다. 실제 장면의 결과는 CSV로 확인한다.
타원이 없는 Quad/Triangle 배치는 최대 6개만 제출하므로 항상 60개를 쓰지는 않는다.
Ring은 384개 정점을 사용하므로 별도 배치 그룹으로 두고, 인접한 Ring끼리는 합친다.

전체 메시를 종류별로 재정렬하지 않아 그림자, 반투명 효과, 오브젝트 겹침 순서를 유지한다.
인스턴스 내/인스턴스 간 primitive 순서는 OpenGL의 순서 규칙을 따른다.
[Khronos Primitive Order](https://wikis.khronos.org/opengl/Primitive_Order)

메시 아틀라스는 GL_TEXTURE_BUFFER + GL_RGBA32F로 저장하고 셰이더에서 texelFetch로 읽는다.
현재 OpenGL 3.3 환경에 맞추었으며, 추가 라이브러리는 사용하지 않는다.
[Khronos Buffer Texture](https://wikis.khronos.org/opengl/Buffer_Texture)

### 합치지 않는 경계

- World 종료: HDR 장면을 후처리한 뒤 UI를 그려야 한다.
- 텍스트 앞: 기존 Windows bitmap 글자의 겹침 순서를 보존한다.
- 명시적인 Flush: HUD 등 호출자가 제출을 완료하는 지점이다.
- Ring ↔ 일반 도형: 공통 정점 수가 과도하게 커지는 것을 피한다.
- 후처리 패스: 입력/출력 framebuffer 및 필터가 달라 별도 호출한다.

빈 큐의 Flush는 실제 제출이나 경계 통계에 포함하지 않는다.
한 프레임 전체를 무조건 한 호출로 만들지는 않는다.

### 비용과 비교 모드

혼합 배치는 CPU의 draw 제출 횟수를 줄이지만, 패딩 정점과 정점 셰이더의 텍스처 접근이 늘어난다.
추가 정점은 면적이 없어 fragment를 생성하지 않지만 vertex 처리 비용은 존재한다.
따라서 draw call 감소 자체를 FPS 개선으로 단정하지 않는다.
`submitted_vertices / useful_vertices`, `flush_ms`, `upload_ms`, `gpu_ms`를 함께 비교해야 한다.

F9로 `mixed`(기본) ↔ `reference`를 전환한다.
reference는 메시 종류별 인접 배치이며 패딩 없이 그린다.
**두 모드 모두 새 캐시·Ring·셰이더를 공유한다.** 과거 536회 코드와 완전히 동일한 기준선은 아니다.
이번 구현에서 배치 정책의 차이를 비교하기 위한 기능이다.

## 3. 파일 기반 메시 캐시

실행 파일 옆 `Cache/primitives_v2.bin`을 사용한다.

| 메시 | 정점 수 | 용도 |
|---|---:|---|
| Triangle | 3 | 지붕 등 삼각형 |
| Quad | 6 | 타일, 사각형, 일반 선분 |
| Ellipse | 60 | 20분할 타원, 그림자 |
| Ring | 384 | 64분할 범위 표시, 화면 픽셀 단위 선 두께 |

총 453개 정점 × 16바이트 = GPU 정적 데이터 7,248바이트.
파일은 헤더 24 + 메시 표 32 + 정점 7,248 = 7,304바이트다.

- 첫 실행/캐시 없음: 생성 → 임시 파일 저장 → 교체 → GPU 업로드.
- 다음 실행: 파일 로드·검증 → GPU 업로드. 캐시된 정점을 다시 계산하지 않는다.
- 검증: magic, 버전, 정확한 파일 크기, 메시 범위, 정점 수, FNV-1a 체크섬, 유한값·좌표 범위.
- 불일치/손상: 재생성 후 저장하고 이유를 이벤트 로그에 남긴다.
- 디렉터리/파일 쓰기 실패: 메모리에서 생성한 메시로 계속 실행하고 실패를 기록한다.
- GPU 버퍼는 렌더러 수명 동안 유지하며 프레임별 정적 메시 업로드가 없다.
- 캐시 파일을 없애면 다음 실행에서 재생성된다. 포맷·분할 수·생성 규칙 변경 시 버전도 올린다.

인스턴스는 64바이트이며 화면 좌표, 색상, 메시 범위, 두께만 매 프레임 업로드한다.
인스턴스 버퍼는 용량을 재사용하고 부족할 때만 확장한다.
`buffer_growths`는 동적 버퍼 확장 횟수이고 `mesh_builds`와 다르다.

이 캐시는 Windows의 little-endian float32 로컬 캐시다. 배포용 교환 포맷이나 게임 저장 데이터가 아니다.
정적 나무·건물 전체를 묶은 프리팹 캐시, 청크 지형의 영구 저장, 동적 좌표 계산 제거는 이번 범위에 없다.
파일 캐시의 주된 효과는 재실행 시 생성 생략이며, 프레임 비용 감소는 GPU 재사용과 Ring 인스턴싱에서 나온다.

## 4. 지속적인 성능 로그

실행 파일 옆 `Logs/perf_날짜_시간_PID_*`에 세 파일을 만든다.
경로는 시작 시 콘솔에 표시한다. Cache/Logs는 .gitignore에 포함했다.

| 파일 | 내용 |
|---|---|
| `_frames.csv` | 프레임별 설정, CPU 시간, draw/인스턴스/업로드/문자/SceneGraph 통계 |
| `_gpu.csv` | frame_id와 해당 프레임의 GPU elapsed ms |
| `_events.log` | 빌드 시각·Debug/Release, GL 드라이버, 캐시 hit/miss/실패, 모드 변경, 1초 요약, 종료 상태 |

렌더 스레드는 CSV 문자열을 모아 약 1초 또는 256 KiB 단위로 넘긴다.
별도 파일 쓰기 스레드가 디스크에 기록하고 flush한다.
대기 큐는 최대 32블록이다. 저장 장치가 밀리면 새 블록을 버리고 `log_dropped_blocks`로 알린다.
열기 실패 시 콘솔 측정은 유지한다. 이후 I/O 실패는 `log_io_failed`와 콘솔에 표시한다.
종료 시 남은 블록을 넘기고 쓰기 스레드가 큐를 처리할 때까지 기다린다.
비정상 종료 시 아직 넘기지 않은 마지막 버퍼는 유실될 수 있다.
세션 파일의 자동 삭제/보존 기간/디스크 용량 제한은 없으므로 장기 수집 파일은 따로 정리한다.
계측 자체의 시계 읽기·CSV 작성·콘솔 출력 비용은 0이 아니다.

### 주요 컬럼 해석

| 컬럼 | 의미 |
|---|---|
| frame_id, time_s | 세션 내 프레임 ID, 초기화 이후 시간 |
| interval_ms | 이전 Display 시작부터 현재 Display 시작까지. 첫 프레임은 0 |
| display_cpu_ms | 이번 Display 시작부터 Swap 종료까지 CPU 경과 시간. CSV 작성/콘솔 출력은 제외 |
| scene, seed | 1=오픈 월드, 2=레벨 1. seed는 레벨 1 생성 seed, 오픈 월드는 0 |
| camera_x/y, zoom, width/height | 비교 시 카메라·해상도 조건 |
| mixed_batch, hdr | 혼합 배치 여부, 실제 HDR 경로 활성 여부 |
| effect_mask | 1=Bloom, 2=edge blur, 4=vignette의 설정 비트. HDR 비활성 시 적용되지 않음 |
| exposure 등 6개 설정 | 노출, Bloom 강도/임계값/반경, 비넷·가장자리 블러 강도 |
| drawcalls | 실제 glDrawArrays + glDrawArraysInstanced 호출 횟수 |
| world_draws, ui_draws | 도형 제출을 World/UI로 분리 |
| copy/extract/blur/composite_draws | 후처리 종류별 호출 횟수 |
| reference_batches | 같은 프레임의 현재 메시 스트림을 종류별로 나눴을 때의 도형 호출 수 |
| instances, triangles/quads/ellipses/rings | 제출 인스턴스 총수 및 종류별 수. 삼각형 primitive 개수가 아님 |
| useful/submitted_vertices | 도형 원래 정점 수 / 패딩을 포함한 제출 정점 수. 후처리 정점 제외 |
| upload_bytes, buffer_growths | 동적 인스턴스 업로드 바이트, GPU 인스턴스 버퍼 용량 확장 횟수 |
| flushes, text/world/explicit_barriers | 비어 있지 않은 도형 제출 횟수와 제출을 요청한 원인 |
| text_strings, glyph_calls, glyph_misses | 출력 문자열, glCallList 호출, 글리프 캐시 miss(실패 포함) |
| mesh_builds | 프레임 중 캐시 메시 생성 수. 정상 실행 중 0. 초기 생성은 events에 기록 |
| scene_visited/culled/drawn | SceneGraph 순회/화면 밖 제외/Draw 호출 수. World/UI 순회를 합산 |
| update_ms | 프레임 사이 실행된 game.Update의 누적 CPU 시간 |
| scene_update_ms | SceneGraph.Update의 누적 CPU 시간 |
| scene_draw_ms, gather_sort_ms | SceneGraph.Draw 전체 / 수집·가시성·정렬 CPU 시간 |
| flush_ms, upload_ms | Renderer.Flush 전체 / 인스턴스 버퍼 할당·업로드 CPU 시간 |
| postprocess_ms, text_ms, swap_ms | 후처리 제출, 글자 출력, SwapBuffers의 CPU 경과 시간 |
| gpu_skipped | 타이머 미지원 또는 8개 query가 모두 사용 중이라 측정을 생략한 프레임 |
| log_dropped_blocks, log_io_failed | 누적 로그 블록 유실, 파일 쓰기 실패 여부 |

CPU 타이머는 **포함 관계**다. 예를 들어 scene_draw_ms에 flush_ms와 text_ms가 포함될 수 있고,
flush_ms에는 upload_ms가 포함된다. 모두 더해서 프레임 시간으로 계산하면 안 된다.
scene_visited는 두 번 순회하면 같은 Actor를 두 번 센다. 고유 Actor 수가 아니다.

OpenGL draw* 제출 외에 Windows 글자는 glCallList/glBitmap으로 그린다.
따라서 글자 출력은 drawcalls에 포함하지 않고 glyph_calls/text_ms로 별도 집계한다.
`glDrawBuffer`는 렌더 타깃 선택 함수이므로 draw call이 아니다.
향후 glDrawElements 등 새로운 제출 경로를 추가하면 반드시 프로파일러 래퍼도 추가한다.

### GPU 측정

GL_TIME_ELAPSED query 8개를 순환 사용한다. 화면 그리기 직전 시작하고 SwapBuffers 전에 끝낸다.
다음 프레임에서 GL_QUERY_RESULT_AVAILABLE이 참인 결과만 읽는다.
측정을 위해 glFinish를 호출하거나 완료를 기다리지 않는다.
이 방식은 준비 전에 결과를 읽으면 CPU가 대기한다는 OpenGL query 동작을 피한다.
[Khronos Query Object](https://wikis.khronos.org/opengl/Query_Object)

GPU 결과는 늦게 도착하므로 별도 CSV에 원래 frame_id로 저장한다. 현재 프레임에 잘못 붙이지 않는다.
GPU 시간은 해당 GPU 타임라인 구간의 elapsed이며 순수 shader busy 시간만 의미하지는 않는다.
Swap 대기는 포함하지 않는다. 종료 시 미완료 샘플은 기다리지 않고 개수를 이벤트에 기록한다.
콘솔 gpu_ms(ready_avg)는 그 집계 구간에 도착한 결과 평균이며 동일 구간 CPU 프레임과 정확히 일치하지 않는다.
-1은 GPU 결과 없음이다. 분석에서 누락 샘플을 0으로 취급하지 않는다.

## 5. draw call 절감량 계산

기본 후처리는 edge blur용 copy 1 + blur 4, Bloom용 extract 1 + blur 8, 최종 합성 1로 총 15회다.
비넷은 최종 합성에 포함된다. 효과 설정/초기화 성공 여부에 따라 실제 횟수는 달라진다.
따라서 기본 후처리를 유지한 채 전체 draw call을 1회로 만드는 목표는 적절하지 않다.

현재 프레임의 도형 배치 절감률:

```
1 - (world_draws + ui_draws) / reference_batches
```

전체 호출 = world_draws + ui_draws + copy_draws + extract_draws + blur_draws + composite_draws.
reference_batches에는 후처리가 없으므로 drawcalls와 직접 나누지 않는다.
실측하지 않았으므로 536 → 특정 값, FPS 몇 배 같은 결과 수치는 아직 제시하지 않는다.

## 6. 사용자가 실행할 비교 절차

1. 같은 빌드 구성(성능 비교는 Release 권장), 해상도, 카메라, 줌, 후처리 설정을 유지한다.
2. 시작 직후 캐시/글리프 생성과 버퍼 확장 구간이 지난 뒤, 움직이지 않는 장면을 20~30초 수집한다.
3. F9로 reference로 바꾸고 같은 장면에서 수집한다. 다시 mixed로 돌아가 한 번 더 비교한다.
4. 레벨 1은 같은 실행의 동일 seed를 사용한다. 전투·스폰으로 작업량이 달라진 구간은 별도로 분류한다.
5. O/B/F로 효과를 바꾸는 실험은 별도 구간으로 남겨 후처리 비용과 배치 비용을 구분한다.
6. 게임을 정상 종료해 마지막 로그가 저장되도록 한다.
7. Python 3.9 이상에서 프로젝트 루트 기준으로 아래 명령을 실행한다. 실제 CSV 경로로 바꾼다.

```
python tools/analyze_perf.py "x64/Release/Logs/perf_실제세션_frames.csv" --warmup 2 -o reports/perf_session.md
```

분석 스크립트는 같은 접두사의 GPU CSV를 함께 읽어 frame_id로 연결한다.
장면/seed/모드/해상도/줌/효과 설정별로 묶고, 설정 전환 후 2초를 제외한다.
평균·p50·p95·p99·최대값, draw 절감률, 정점 증폭률, 카메라 범위, GPU 샘플 수와 로그 유실을 출력한다.
카메라 위치 및 동적 Actor 수까지 자동으로 같게 맞추지는 않으므로 같은 작업량인지 보고서를 해석해야 한다.
원본 CSV, events, 요약 Markdown을 빌드 식별 정보와 함께 보관하면 구조 변경 전후를 비교할 수 있다.

화면 확인 대상: 삼각형 지붕, 타원 그림자, 반투명 겹침, 한글 HUD, 범위 원의 두께/위치,
카메라 이동·줌, World/HUD 후처리 분리, F9 전환 전후 화면 일치.
캐시 확인 대상: 첫 실행 생성·저장, 다음 실행 hit, 손상 파일 재생성, 쓰기 실패 시 메모리 fallback.
이번 작업에서는 이 실행 확인을 수행하지 않았다.

## 7. 후속 최적화 판단 기준

| 관측 | 후속 방법 | 기대 효과 / 주의점 |
|---|---|---|
| draw는 줄지만 GPU 시간이 증가 | 더 세분한 정점 예산, 순서 보존 동적 정점 배치, 타원용 해석적 shader 비교 | 패딩을 줄이는 대신 호출/업로드/픽셀 비용이 달라짐 |
| text_ms/glyph_calls가 큼 | 한글 글리프 texture atlas + quad batching | 레거시 bitmap 제출과 텍스트 경계를 줄임. 줄바꿈·글리프 수명 관리 필요 |
| upload_ms가 큼 | 여러 인스턴스 버퍼 순환, orphaning 또는 fence 기반 스트리밍 | 사용 중인 버퍼를 덮어쓸 때 생길 수 있는 드라이버 대기 완화 |
| gather_sort_ms가 큼 | 공간 인덱스, 청크 단위 가시성, 정렬 키 캐시 | 매 프레임 전체 Actor 순회와 정렬 비용 절감 |
| Draw 내부 CPU 비용이 큼 | 정적 건물·나무의 로컬 도형 프리팹 캐시, GPU 좌표 변환 | 오브젝트 조립·투영 계산 절감. 동적 색/변형의 무효화 규칙 필요 |
| 정적 지형 비중이 큼 | 청크별 정적 배치/dirty 갱신 | 지형 명령 재구성과 업로드 감소. 청크 캐시 메모리 상한/퇴출 필요 |
| 후처리 GPU 비용이 큼 | blur 해상도·반복 수·활성 조건 조정 | 픽셀 및 대역폭 비용 감소. Bloom 분위기 품질과 비교 |
| 고사양 API로 전환 | multi-draw indirect 등 별도 백엔드 검토 | 현재 3.3 필수 기능으로 가정하지 않음. API 호출 수와 GPU 작업 수를 구분 |

메시 캐싱은 생성/업로드를 줄이고, 배치는 제출 횟수를 줄이며, 컬링은 그릴 대상을 줄인다.
세 기법의 효과를 각기 다른 계측값으로 확인하고, 프레임 시간과 화면 품질을 최종 판단 기준으로 삼는다.

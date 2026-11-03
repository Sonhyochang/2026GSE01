# FreeGLUT → GLFW 전환

2026-11-03. 빌드·게임 실행·실제 FPS/GPU 성능 측정은 수행하지 않았다. 아래는 구현 및 정적 점검 결과다.

## 빌드와 라이브러리

기존 SimpleGame.sln을 Visual Studio의 C++ 개발 도구(v143)와 Windows SDK가 설치된 PC에서 연다.
Debug/Release, Win32/x64 네 구성을 유지한다. 추가 패키지 설치·다운로드·CMake 실행은 필요하지 않다.

- GLFW 3.4: SimpleGame/Dependencies/GLFW/3.4. 원본 소스·헤더·라이선스를 포함한다.
- Dependencies/GLFW/GLFW.props: upstream CMake의 Win32/null/컨텍스트/시간/스레드 소스 21개를 직접 컴파일한다.
- GLEW 2.2.0: SimpleGame/Dependencies/GLEW/2.2.0. 공식 생성 헤더와 소스·라이선스를 포함한다.
- Dependencies/GLEW/GLEW.props: glew.c를 GLEW_STATIC/GLEW_NO_GLU로 컴파일한다.
- 외부 GLFW/GLEW DLL과 아키텍처별 미리 빌드된 .lib에 의존하지 않는다. CRT와 아키텍처는 현재 구성에 따른다.
- 기존 GLEW .lib는 LIBCMT 지시자를 가지고 있어 사용하지 않는다. 헤더 진입점 Dependencies/glew.h는 새 헤더로 연결한다.
- 프로젝트 링크에서 FreeGLUT 및 GLEW 바이너리를 제거하고 네 구성 모두 opengl32.lib를 명시한다.
- MSBuild props의 소스 경로는 MSBuildThisFileDirectory, 기타 라이브러리 경로는 ProjectDir 기준이다.
- GLFW/GLEW 소스는 Debug에서도 최적화하고 애플리케이션과 같은 CRT를 쓴다. vendor C 파일에는 C++ PCH를 사용하지 않는다.

다른 환경은 다른 Windows 개발 PC를 의미한다. 현재 렌더러의 GDI 글꼴과 모니터링 Winsock 등은 Windows 전용이다.
이 변경만으로 Linux/macOS에서 게임 전체를 빌드할 수 있는 것은 아니다.
공식 배포본에 포함된 예제·도구는 애플리케이션 빌드 대상이 아니다. 이전 FreeGLUT 파일은 활성 프로젝트에서 참조하지 않는다.

## 창과 입력

창, 키, 스크롤, framebuffer resize, focus, iconify와 swap을 GLFW로 교체했다.
OpenGL 3.3 compatibility·double buffer·depth24·MSAA0을 명시한다.
기존 한국어 GDI bitmap font가 display list를 사용하므로 core profile로 바꾸지 않는다.
창의 논리 크기와 framebuffer 픽셀 크기를 구분해 DPI 환경에서 렌더 타깃을 맞춘다.

WASD/Space/Tab/숫자/대괄호/확대 축소 및 F8/F9를 연결했다. 키 반복은 무시한다.
Shift 상태가 달라져도 눌렀을 때의 기호로 release를 처리한다. 문자 입력용 IME 콜백은 게임 이동에 사용하지 않는다.
포커스 상실·최소화 시 입력을 비워 이동이 남지 않게 한다. 소수 스크롤 입력은 누적해서 적용한다.
Escape와 닫기 버튼은 같은 종료 루프를 거친다. 저장 → game/renderer 해제 → GPU 프로파일러 해제 → window/context 파괴 순서다.

## 프레임 루프

- 기본: swap interval 0 + 60Hz deadline. 남은 시간은 glfwWaitEventsTimeout으로 기다린다.
- SimpleGame.exe --uncapped: 소프트 제한·VSync 모두 끄고 처리량을 비교한다.
- SimpleGame.exe --vsync: swap interval 1, 추가 소프트 제한 없이 디스플레이 동기화에 맡긴다.
- 무제한과 VSync 옵션을 동시에 지정하면 오류로 알린다. 드라이버 강제 VSync 설정은 별도 확인 대상이다.
- 기본 제한 모드에서는 timeBeginPeriod(1)을 요청하고 종료 시 균형 있게 해제한다. Win32 대기의 15.6ms 단위 반올림 영향을 줄이며, 1ms 미만의 남은 시간도 최소 1ms 대기로 처리해 0ms busy spin을 피한다. 실제 제한 주기는 OS 스케줄링 오차를 포함한다.
- 입력으로 대기가 일찍 끝나도 같은 deadline까지 다시 기다린다. busy spin이나 매 프레임 파일/리소스 생성은 추가하지 않는다.
- deadline은 프레임 시작 기준이다. 느린 프레임에 추가 16ms를 더 기다리지 않고 즉시 다음 프레임을 처리한다.
- 최소화 또는 framebuffer 0 크기에서는 그리기·swap을 생략하고 NPC 시뮬레이션을 20Hz로 이어간다.
- 최소화 중 누적된 CPU scope는 복원 후 첫 프레임에 몰아서 집계하지 않는다.

이전은 16ms GLUT 타이머로 갱신했다. 기본값 60Hz는 무제한 렌더링으로 CPU 사용량을 급증시키지 않기 위한 정책이다.
VSync를 기본으로 강제해 기존 30~50FPS 구간을 모니터 주기에 맞춰 제한하는 동작은 피한다.
렌더러·메시 배치·후처리·사회 시뮬레이션 알고리즘은 전환 대상으로 수정하지 않았다.

## 성능 확인 방법

기존 drawcall/FPS/CPU/GPU CSV와 비동기 GPU query를 유지한다.
GPU 타이머는 종전과 같이 Update 이후 Draw 직전에 시작한다. CPU Update는 pending scope로 이어 받는다.
프레임 제한 대기는 render/swap CPU 시간 밖에 있고 interval_ms에는 포함된다.
events.log에 GLFW 버전·pacing 모드·framebuffer 크기와 최소화/복원 사건을 기록한다.

같은 PC·전원 정책·Release x64·해상도·줌·카메라·효과·진행 시간으로 이전/이후를 최소 3회 비교한다.
F8 재로딩·창 크기 변경·최소화·포커스 전환·최초 GPU/폰트 캐시 생성 구간은 비교에서 제외한다.
60FPS 제한에서 FPS가 같다는 이유로 처리량이 같다고 판단하지 않는다. CPU 구간과 GPU CSV도 함께 확인한다.
이전 GLUT의 16ms 제한과 새 기본 60Hz 제한 차이가 있으므로 interval_ms 차이와 실제 작업 시간 차이를 구분한다.
후보 --uncapped 실행은 처리량/병목 확인용이며 기존 기본 제한 세션의 FPS와 직접 동등 비교하지 않는다.

```powershell
python tools/compare_framework_perf.py baseline_frames.csv glfw_frames.csv --skip-seconds 10 --output reports/glfw_comparison.json
```

표준 라이브러리만 사용한다. 평균·중앙값·p95 및 평균 변화율을 JSON으로 기록하고 렌더 조건이 다르면 알린다.
GPU 시간은 별도의 *_gpu.csv에서 비교한다. 도구 결과가 자동으로 성능 보장을 의미하지는 않는다.
확인 기준: 같은 장면의 drawcall/업로드량이 이유 없이 증가하지 않는지, CPU/GPU 작업 시간에 반복적인 악화가 없는지,
p95 프레임 지연·키 입력·마우스 휠·DPI resize·최소화 후 복원·종료가 정상인지 확인한다.

실행하지 않은 상태이므로 성능 저하가 없다고 단정하지 않는다. 정적 점검은 소스/프로젝트 참조, 네 구성의 링크,
vendor 소스 목록, FreeGLUT 활성 의존 제거, 헤더 일치 및 Python 분석 도구 문법을 대상으로 한다.

공식 기준: https://www.glfw.org/docs/3.4/quick.html 및 https://www.glfw.org/docs/3.4/compile.html

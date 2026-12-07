# Pixellica Virtual Console — SDL3 데스크톱 시뮬레이터

로컬 게임 폴더를 읽는 HOME 메뉴와 같은 창에서 게임을 실행하는 선택 개발 도구입니다.
실물 CPU/OS 에뮬레이터는 아닙니다. 게임 패키지·두 화면·버튼 규격은
[게임기 프로필과 패키지 규격](console-profile.md)이 기준입니다.

## 빌드와 독립 실행 폴더

```sh
cmake -S . -B build-console -DCMAKE_BUILD_TYPE=Debug \
  -DPIXELICA_PLATFORM=SDL3 -DPIXELICA_FETCH_SDL3=ON \
  -DPIXELICA_BUILD_SIMULATOR=ON -DPIXELICA_WARNINGS_AS_ERRORS=ON
cmake --build build-console --target pixelica_console console_sample console_model_test --parallel
./build-console/PixellicaConsole/pixelica_console
cmake --install build-console --component simulator --prefix dist/PixellicaConsole
```

정확한 SDL 3.4.18이 설치돼 있으면 FETCH를 생략할 수 있습니다. Visual Studio에서는
빌드/설치에 `--config Debug`, CTest에 `-C Debug`를 붙입니다.
`PixellicaConsole/` 전체를 함께 옮기세요. 그 안의 `games/`에 게임 폴더를 복사합니다.
설치된 `developer-template/`은 기본 game.c·헤더·아이콘·CMake·프로필 설정을 제공합니다.
게임 SDK는 별도로 설치합니다. 다른 목록은 `--games /absolute/path/to/games`로 열 수 있습니다.

## HOME

게임을 ID 순으로 정렬하고 마지막에 책장 모양 **All Games** 버튼을 붙입니다.
아래는 빈 점선 슬롯을 포함해 항상 6칸입니다. 게임이 7개면 첫 페이지 6게임,
두 번째 페이지 1게임 + 전체 보기 + 빈칸 4개입니다. 빈칸은 선택되지 않습니다.
전체 보기는 위 화면에 실제 게임만 4열×3행씩 표시합니다. 최대 256게임을 읽습니다.
게임 그림은 매니페스트의 아이콘 경로를 읽고 테두리와 함께 표시합니다.

HOME 텍스트는 Nanum Gothic 안티앨리어싱으로 표시하고 게임 화면은 정수 2배로 표시합니다.
실행 중 아래 HOME 메뉴는 게임이 그리는 보조 화면으로 바뀝니다. 샘플은 지도와 가방을 그립니다.
다운로드·앨범·친구는 준비 중 화면이며 설정은 현재 프로필과 조작 안내입니다.

## 조작

- HOME 선택: 방향키/WASD, D-pad/스틱, 마우스 클릭·휠. 길게 누르면 반복합니다.
- 실행/이어하기: Enter/Space/Z, 게임패드 남쪽 버튼, 미리보기 클릭 또는 타일 더블클릭.
- 게임 종료·콘솔 HOME 복귀: 맨 아래 작은 HOME 버튼, 키보드 Home 또는 패드 Guide. 저장 성공 후 게임만 종료합니다. Tab/Back으로 HOME 버튼에 포커스를 주고 A/Enter로 누를 수도 있습니다.
- Esc/Start는 게임 소유 메뉴 입력으로 전달합니다. 호스트의 공통 일시정지 메뉴는 표시하지 않습니다. 포커스를 잃으면 게임 화면·상태를 유지하며 일시적으로 업데이트만 멈춥니다.
- 시스템 메뉴: Tab/아래 방향, 게임패드 Back. 위 방향으로 게임 선택에 돌아갑니다.
- 게임 종료: HOME에서 C/게임패드 서쪽 버튼. 새로고침: HOME에서 F5.
- 게임 입력: 방향키 + A/B/X/Y. 키보드 Z/X/C/V와 남쪽/동쪽/서쪽/북쪽 버튼에 대응합니다.
  게임에는 마우스 좌표·터치·아날로그 값을 전달하지 않습니다.

## 실행·저장

create/frame/lower_frame/checkpoint/destroy를 갖춘 네이티브 SDK 어댑터를 사용합니다.
상태 업데이트는 frame에서 한 번만, 아래는 lower_frame에서 그립니다. 두 화면 모두 필수입니다.
HOME에서는 업데이트를 멈추며 다시 선택하면 상태를 유지한 채 이어갑니다.
게임 전환·새로고침·종료 전 저장 실패는 전환을 막고 표시합니다.
저장 루트는 SDL 사용자 데이터 폴더이며 `--save-root folder`로 변경할 수 있습니다.
샘플은 게임 ID별 체크포인트에 플레이어 위치를 저장합니다. 기존 PC 저장 어댑터의 Windows
ANSI 경로 제한·정전 내구성 제한은 유지됩니다. 게임의 오디오 스레드 일시정지는 별도 확장 범위입니다.

## 테스트와 캡처

```sh
ctest --test-dir build-console -R '^console_' --output-on-failure
./build-console/PixellicaConsole/pixelica_console --hidden --self-test --save-root build-console/test-saves
./build-console/PixellicaConsole/pixelica_console --hidden --frames 2 --capture home.bmp
```

`--select N`은 0부터 시작하는 아래 인덱스, `--all`은 전체 목록, `--play`는 자동 실행입니다.
캡처는 마지막 프레임의 BMP입니다. hidden은 SDL dummy/software 드라이버입니다.
모델·SDL 가상 패드·마우스 HOME 조작·게임 입력 제한·체크포인트 재로드·7게임·빈 목록·프로필
불일치·빈 슬롯 픽셀·게임 전용 아래 화면을 검사합니다. 물리 게임패드와 Windows/Linux 실행은
macOS 로컬/ASan 검증과 별개입니다.

게임 내부 메인 메뉴·일시정지·뒤로 가기는 게임 자체 상태로 처리합니다.
과거 `PIXELICA_CONSOLE_FRAME_HOME` 반환값은 이제 게임을 종료하지 않습니다. 호스트 HOME 행동만
게임 종료·목록 복귀로 연결합니다. 저장 실패 시 상태를 유지하며 HOME 버튼을 다시 눌러 재시도합니다.
프로그램 종료는 창 닫기로 수행합니다.
Esc/Start 확장은 입력 끝의 menu_pressed/menu_held입니다. 새 게임은 create에서 host.size가
input_size 필드를 포함하고 input_size가 새 입력 구조체 크기 이상인지 확인한 뒤 읽습니다.
이전 게임 어댑터가 자체 메인 메뉴를 건너뛰고 플레이를 생성한다면 어댑터에서 게임의 기존 메뉴를
연결해야 합니다. 시뮬레이터는 게임 내부 메뉴를 대신 만들지 않습니다.
게임 이름은 아래 아이콘 상자 밑에 표시하며 긴 이름은 말줄임합니다. 전체 제목은 위 미리보기에 표시합니다.

## 화면 버튼과 키 바인딩 (2026-10-27)

게임 화면 아래의 방향 패드와 A/B/X/Y 버튼은 마우스로 누르거나 누른 채 유지할 수 있습니다.
키보드·게임패드 입력과 합쳐 같은 게임 버튼으로 전달하며, 화면 밖에서 마우스를 놓거나 포커스를 잃으면 마우스 버튼 상태를 해제합니다.
HOME은 맨 아래에 별도로 유지합니다. 게임 해상도는 바뀌지 않고 호스트 표시 영역만 800×1040으로 확장했습니다.

`Key bindings` 또는 **F6**로 설정을 열고 변경할 항목을 클릭한 다음 새 키를 누릅니다.
방향키·Enter로 항목 선택, Esc로 입력 취소/설정 닫기도 가능합니다. 설정 중에는 게임 업데이트와 입력을 멈춥니다.
새 키 하나를 지정하면 해당 동작의 기존 별칭 키를 대체합니다. 다른 동작과 중복된 키 및 F5/F6는 거부합니다.
F5는 목록 갱신, F6는 설정 열기로 예약되며 키 지정 대기 중 Esc는 취소이므로 다른 키로 지정할 수 없습니다.
`Restore defaults`는 기본 바인딩을 복원합니다. 게임패드 버튼 매핑은 기존 그대로이며 이 설정은 키보드용입니다.

기본 A = Z / Enter / Space, B = X, X = C, Y = V입니다. 방향은 화살표/WASD,
게임 메뉴는 Esc, HOME은 Home, 시스템 메뉴 포커스는 Tab입니다. 각 화면 버튼 아래에 주 바인딩을 표시합니다.
변경은 즉시 사용자 저장 루트의 `controls.ini`에 임시 파일 교체 방식으로 저장하며 재실행 때 읽습니다.
`--save-root`를 지정하면 그 폴더에 저장합니다. 저장 실패 시 이전 바인딩을 유지하며,
잘못된 설정 파일은 기본값으로 대체합니다. 네이티브 게임 패키지의 입력 규격은 바꾸지 않습니다.

`--bindings --hidden --frames 2 --capture bindings.bmp`로 설정 화면을 캡처할 수 있습니다.
`console_controls`는 키 변경·충돌·파일 재로드·기본값 복원·잘못된 설정·버튼 히트 테스트를 검사합니다.
SDL smoke는 설정 UI에서 실제 바인딩·저장·충돌 거부, 설정 중 게임 정지와 A/B/X/Y 화면 입력을 검사합니다.


## 성능 오버레이와 보고서 (2026-10-28)

게임 실행 중 **F7**로 성능 오버레이를 켜고 끈다. `--performance`로 켠 상태에서 시작할 수도 있다.
화면에는 표시 FPS, 게임 콜백·하단 렌더 평균 시간, p95 상한, 프로세스 RSS 최고 샘플,
60fps 예산(16.667ms) 초과 횟수가 나온다. 통계는 현재 게임 실행 세션 전체 기준이다.
F5/F6/F7은 호스트 예약 키다.

게임 ABI가 업데이트와 상단 렌더를 한 콜백으로 제공하므로 해당 두 비용은 합산한다.
SDL 화면 변환·호스트 UI·Present·대기 시간은 게임 콜백 통계에서 제외한다.
표시 FPS는 호스트 화면의 평활 값이며 게임 처리 가능 FPS나 최소 사양을 뜻하지 않는다.
p95는 0.1ms 히스토그램의 상한이며 100ms 이상 구간은 세션 최대값을 사용한다.
메모리는 게임 전용 할당량이 아니라 전체 시뮬레이터 프로세스 RSS다.
로드 직전 기준과 첫 프레임 및 60프레임마다의 최고 샘플을 기록하므로 순간 피크는 놓칠 수 있다.
지원되지 않는 OS의 RSS는 0으로 기록한다.

기본 보고서 경로는 `<save-root>/reports/<게임ID>-<세션번호>.json`이다.
600 게임 프레임마다, 체크포인트 저장 후, 게임 언로드 때 임시 파일을 거쳐 갱신한다.
세션마다 새 파일이 생기며 자동 삭제하지 않는다. 저장 실패는 stderr에 기록하고 실행 결과를 실패로 표시한다.
`--reports 폴더`로 저장 위치를 바꾼다. 로딩 시간과 체크포인트 최대 시간도 포함한다.

전체 로컬 게임을 같은 조건으로 비교하려면 다음 도구를 실행한다.

```sh
python3 tools/simulator/benchmark.py \
  --console build-macos-sdl/PixellicaConsole/pixelica_console \
  --games dist/PixellicaConsole/games \
  --output output/performance/latest --ticks 3600
```

게임별로 별도 프로세스를 사용하고 임시 세이브 폴더를 만들어 종료 후 삭제한다.
실제 사용자 저장 데이터는 사용하지 않는다. `summary.json`에는 측정 시각·OS·아키텍처,
CPU 논리 개수, 실행 파일/게임 패키지 해시, 패키지 크기를 함께 기록한다.
직접 실행할 때는 `--benchmark 3600 --select 0`을 사용한다.
이 모드는 숨김 소프트웨어 SDL에서 고정 1/60초 입력으로 3600번 호출하며 실제 60초를 기다리지 않는다.
워밍업을 제외하지 않으며 입력 없는 시작 장면만 측정한다. 메뉴가 있는 게임이면 메뉴 비용이다.
최악의 전투·이펙트·큰 맵 부하는 별도로 플레이하며 측정해야 한다.
최종 임베디드 최소 사양은 목표 보드에서 같은 게임을 다시 측정해 결정한다.


### 설치된 게임 측정 기록 — 2026-10-28

macOS arm64, 논리 CPU 14개, 호스트 Debug 및 설치된 게임 바이너리 그대로 측정했다.
게임별 3600 프레임, 새 임시 세이브, 입력 없는 초기 장면이며 SDL 표시는 제외한다.

| 게임 | 처리 평균 | p95 상한 | 최대 | 16.667ms 초과 | 프로세스 RSS 최고 샘플 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Aquamatic | 14.552ms | 16.3ms | 26.793ms | 85 / 3600 | 27.25MiB |
| Moonlight Valley | 0.451ms | 0.5ms | 1.827ms | 0 / 3600 | 22.67MiB |

전체 기록은 output/performance/2026-10-28/summary.json에 저장했다.
게임 바이너리 최적화 옵션은 확인하지 않았고, 이 수치를 임베디드 최소 사양으로 환산하지 않는다.

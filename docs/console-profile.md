# Pixellica Console 게임 패키지 규격 1

시뮬레이터 실행 폴더는 독립적으로 옮길 수 있습니다. 그 안의 `games/`에 게임 폴더를
복사하고 프로그램을 실행하거나 HOME에서 F5를 누르면 목록이 갱신됩니다.

```text
PixellicaConsole/
  pixelica_console          # Windows: pixelica_console.exe
  console-assets/           # HOME 글꼴 + 라이선스, 함께 이동
  console-profile.json      # 기기 프로필 참조 (편집해도 기기 사양은 바뀌지 않음)
  games/
    my-game/
      game.ini
      game.so               # 플랫폼별 네이티브 모듈
      assets/
        icon.bmp
  developer-template/       # SDK 기반 게임 시작 프로젝트
```

## 게임기 프로필: pixellica-dual-v1

| 항목 | 기준 |
|---|---|
| 위 화면 | 320×240 RGB565, 76,800픽셀 |
| 아래 화면 | 320×80 RGB565, 25,600픽셀, 게임 전용 |
| 표시 | 두 화면을 각각 최근접 정수 2배로 표시 |
| 업데이트 | 60Hz 고정 스텝, 프레임당 1/60초 |
| 게임 입력 | UP/DOWN/LEFT/RIGHT/A/B/X/Y, held와 pressed |
| 마우스·터치·아날로그 | 게임에는 전달하지 않음. 마우스는 HOME 조작에 사용, 스틱은 방향 버튼으로 변환 |
| HOME | 맨 아래 전용 버튼, Home/Guide. 게임 종료 후 콘솔 HOME 복귀 |
| 저장 | 게임 ID별 체크포인트, HOME·종료·게임 전환 전에 저장 |
| 아이콘 | 128×128 BMP, 최대 4 MiB |

두 프레임버퍼를 합한 크기는 200 KiB입니다. 이것은 게임 전체 메모리 제한이 아닙니다.
현재 네이티브 호스트는 메모리·CPU·파일 접근을 격리하거나 강제 제한하지 않습니다.
16.67ms는 60Hz의 시간 예산이며 해당 성능을 자동으로 보장하지 않습니다.
실물 기기의 메모리·스토리지·성능이 확정되면 별도 하드웨어 프로필로 정의합니다.

## game.ini (UTF-8, 필수)

```ini
format=1
profile=pixellica-dual-v1
abi=1
id=my-game
title=내 게임
platform=macos-arm64
library=game.so
icon=assets/icon.bmp
top=320x240
bottom=320x80
fps=60
input=buttons
color=7595BD
```

`color`만 선택 항목입니다. 나머지는 필수입니다. 이름은 `title`, 아이콘 위치는 `icon`,
실행 모듈 위치는 `library`입니다. game.ini가 위치한 게임 폴더가 상대 경로의 기준입니다.

- ID: 저장소 규칙과 동일하게 소문자 영숫자·하이픈·밑줄, 최대 32자, 처음/끝은 영숫자.
- 제목: UTF-8 최대 128바이트. 언어마다 글꼴 지원 범위도 확인하세요.
- 모듈: 게임 폴더의 파일 이름. 호스트와 동일한 OS·CPU·ABI로 빌드해야 합니다.
- 아이콘: 상대 경로를 지원합니다. 절대 경로·`..`·빈 경로 요소·백슬래시는 거부합니다.
- 플랫폼 태그: 예를 들어 macos-arm64, macos-x86_64, windows-x86_64, linux-x86_64.
  템플릿이 빌드 대상에 맞게 자동 생성합니다. 메타데이터가 맞더라도 실제 바이너리가 다르면 로드 실패합니다.
- 해상도/입력/업데이트/ABI/프로필 불일치, 필수 파일 누락, 잘못된 아이콘은 목록에서 제외합니다.
  HOME 상태줄에는 제외 개수가, 터미널에는 패키지별 이유가 표시됩니다.

기존의 간단한 id/title/library 매니페스트는 이 규격에 맞게 항목을 추가해야 합니다.
게임이 .app/.exe로 독립 실행되는 빌드는 계속 유지할 수 있습니다. 시뮬레이터용 모듈은 선택
프런트엔드이며 별도 고유 확장자를 강제하지 않습니다.

## 개발 템플릿

`developer-template/`을 복사하면 `game.c`, ABI 헤더, 기본 아이콘, CMake 설정이 있습니다.
엔진 SDK는 별도로 설치하고 경로를 지정합니다. 템플릿은 2D SDK와 UI 패키지를 사용합니다.
Linux 공유 모듈에 연결할 정적 SDK는 PIC로 빌드해야 합니다.

```sh
cmake -S developer-template -B my-game-build \
  -DCMAKE_PREFIX_PATH=/absolute/path/to/installed-sdk \
  -DPIXELICA_CONSOLE_GAME_ID=my-game \
  -DPIXELICA_CONSOLE_GAME_TITLE="내 게임"
cmake --build my-game-build --config Debug
```

생성한 `my-game-build/game/` 폴더를 `games/my-game/`으로 복사합니다.
이 출력에는 game.ini, 플랫폼별 모듈, icon.bmp가 함께 들어갑니다.

`game.c`의 create/frame/lower_frame/checkpoint/destroy를 게임에 연결하세요.
위 frame은 상태를 한 번 업데이트하고 위 화면을 그립니다. lower_frame은 같은 상태의 아래 화면만
그립니다. 이 프로필은 두 콜백을 모두 요구합니다. 입력 포인터 필드는 ABI 호환용으로 남겨 두되
항상 좌표 -1/버튼 0을 전달합니다. HOME에서는 업데이트를 중단하고 체크포인트를 저장합니다.

## 소스에서 폴더 만들기

```sh
cmake --build build-console --target pixelica_console console_sample
cmake --install build-console --component simulator --prefix dist/PixellicaConsole
```

Debug/Release 등 다중 구성 생성기는 install에도 `--config Debug`를 지정하세요.
현재 macOS 검증 빌드는 SDL3를 정적으로 연결하여 이 폴더에 별도 SDL 라이브러리가 필요 없습니다.
동적 SDL 패키지를 사용하는 빌드는 해당 런타임도 함께 배포해야 합니다.
사용자 게임을 보존하려면 새 배포 폴더를 만든 뒤 games/를 옮기는 방식을 권장합니다.

게임 자체 메인 메뉴·일시정지는 게임이 소유합니다. Esc/Start는 input.menu_pressed/menu_held로
전달하며 호스트는 그 입력으로 게임을 종료하지 않습니다. 해당 확장은 create에서 host.size와
host.input_size로 지원 여부를 확인한 뒤 읽습니다. 템플릿 game.c가 확인 방법을 제공합니다.
콘솔 게임 종료·HOME 복귀는 맨 아래 HOME 행동으로만 수행합니다. 예전 FRAME_HOME 반환은
종료 요청으로 처리하지 않습니다. 게임은 내부 메뉴 복귀에 exit()를 호출하면 안 됩니다.
포커스가 없어지면 같은 화면과 상태를 유지한 채 업데이트를 멈추고, 돌아오면 재개합니다.

## 화면 버튼·키보드 설정

게임 화면 아래의 방향 패드와 A/B/X/Y는 마우스 클릭/홀드를 지원하며 키보드·패드와 병합됩니다.
`Key bindings` 또는 F6로 키보드 설정을 열고 항목을 선택해 새 키를 지정하세요.
기본 A/B/X/Y는 Z/X/C/V이며 A는 Enter/Space도 가능합니다. 다른 동작과의 중복 및 F5/F6는 거부합니다.
설정은 사용자 저장 루트 controls.ini에 저장되며 재실행 후 유지됩니다. 기본값 복원도 제공합니다.
이 설정은 호스트 입력 매핑이며 게임 화면 해상도와 버튼 ABI는 바꾸지 않습니다.


## 성능 측정

게임 실행 중 F7로 성능 오버레이를 전환합니다. F7은 키 바인딩에 사용할 수 없는 예약 키입니다.
게임 세션별 JSON 보고서는 저장 루트의 reports 폴더에 자동 저장합니다.
`--reports 폴더`로 경로를 변경하고 `--performance`로 오버레이를 켠 상태에서 시작합니다.
`--benchmark 3600 --select 0`은 첫 게임을 임의 입력 없이 고정 60Hz 3600프레임 실행합니다.
직접 벤치마크할 때는 `--save-root 별도테스트폴더`를 지정해 사용자 세이브와 분리하세요.
게임 콜백 통계는 업데이트/상단 렌더와 하단 렌더 비용이며 SDL 화면 표시 비용을 제외합니다.
메모리는 전체 호스트 프로세스의 RSS 샘플입니다. 기본 장면 수치는 하드웨어 최소 사양이 아닙니다.
전체 게임 비교 도구와 자세한 범위는 소스의 tools/simulator/benchmark.py와 docs/simulator.md를 참고하세요.

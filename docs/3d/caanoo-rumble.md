# 카누 진동을 게임에 연결하기

카누 펌웨어의 `libdge20.so`에서 DGE 진동 함수를 불러온다. 이전 SDL_Vibrate 방식으로 빌드한 플레이어는 다시 빌드해야 한다. 진동 장치나 라이브러리를 열지 못해도 게임은 계속 실행된다.

공용 헤더가 `DGE_HapticOpen()`, `DGE_HapticEnable(1)`, `DGE_HapticPlay(ms,126)` 순서로 호출한다. 요청 시간이 지나면 `DGE_HapticStop()`을 명시적으로 호출한다. 실기에서 70ms와 110ms 요청 모두 재생 중 상태 1과 정지 후 상태 0을 확인했다.

## Dumlet 게임

Dumlet Studio의 `runtime/iso/studio/studio.dum`에 정의된 `rumble(int ms)`를 쓴다. 게임에서 함수를 다시 선언할 필요는 없다. 플레이어는 `worldOp(23,ms,0,0,0,0)`을 처리해야 한다.

```dum
rumble(80);   // 80ms 동안 진동 요청
rumble(0);    // 즉시 정지
```

- 밀리초 값은 최대 180으로 제한된다. 0 이하이면 정지한다. 진동 중에 들어온 추가 요청은 무시한다. 입력을 처리하는 프레임에서 종료 시간을 확인하므로 실제 지속 시간은 프레임 간격에 따라 달라진다.
- 공격이 확정된 순간 한 번 호출한다. 매 프레임 반복되는 그리기 함수에서는 호출하지 않는다. 일시정지, 타이틀 복귀, 진동 비활성화 시 `rumble(0)`을 호출한다. 플레이어도 메뉴 버튼 감지와 게임 종료 시 모터를 정지한다.
- PC와 자동 테스트, 진동 장치를 열 수 없는 기기에서는 건너뛴다. 효과 감소나 진동 설정은 각 게임에서 호출 전에 확인한다.

### Blaze Storm 적용 위치

`~/works/caanoo-projects/blaze-storm-dumlet/blaze.dum` 기준 추천값이다.

| 이벤트 | 위치 | 호출 |
|---|---|---|
| 피격 | `takeHit`에서 무적 검사 통과 후 `hull--` 직후 | `rumble(70);` |
| 노바 | 발동 조건을 통과하고 `bombs--` 직후 | `rumble(110);` |
| 보스 격파 | 보스 체력이 처음 0 이하가 되는 순간 | `rumble(160);` |
| 일시정지 | `paused`가 1로 바뀔 때 | `rumble(0);` |

### 빌드

기존 플레이어는 23번 명령을 해석하지 못한다. 새 플레이어와 바이트코드를 함께 패키징한다. 현재 작업 폴더에는 새 플레이어가 빌드되어 있다. 플레이어를 다시 빌드할 때는 SDK와 컴파일러가 준비된 Studio에서 아래 명령을 실행한다.

```bash
cd ~/works/dumlet-studio
make -C runtime/iso/studio players
```

Blaze Storm의 Dumlet 버전에서 Link용 패키지를 만든다.

```bash
cd ~/works/caanoo-projects/blaze-storm-dumlet
make STUDIO="$HOME/works/dumlet-studio" link-package
```

결과물은 `dist/link.zip`이다. 실기에서 피격, 노바, 보스 격파를 한 번씩 발생시키고 일시정지와 게임 종료 후 진동이 남지 않는지 확인한다.

## C로 만든 게임

`~/works/caanoo-projects/blaze-storm`은 C 버전이다. 이 프로젝트의 Makefile은 이미 `runtime/iso`를 헤더 경로에 넣는다. 카누용 링크 옵션에 `-ldl`을 추가한다. SDL 이벤트 루프가 있는 C 파일 한 곳에만 `#include "rumble.h"`를 추가한다. 아래 세 함수를 같은 파일에서 호출한다.

```c
iso_rumble(110);          // 노바 발동 직후
iso_rumble_poll(paused);  // 매 프레임 입력 처리 후 호출. 일시정지 상태면 즉시 정지
iso_rumble_close();       // 게임을 종료할 때 SDL_Quit 전에 호출
```

플레이어와 같은 구현을 사용한다. PC에서는 세 함수가 모두 아무 동작도 하지 않는다. 헤더를 변경했을 때는 Makefile의 의존성에 `$(ISO)/rumble.h`를 추가하거나 강제로 다시 빌드한다.

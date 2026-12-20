# OpenGL ES 1.1 · 두 큐브

Studio 루트에서 아래 명령을 실행한다. Linux PC는 32비트 SDL, EGL, GLES 1.x와 Mesa가 필요하다.

```bash
sudo apt-get install libegl-dev:i386 libgles-dev:i386 libgl1-mesa-dri:i386
# Ubuntu 24.04에서 eglCreateContext가 0x3003으로 실패하면 별도 Mesa 22를 준비한다.
bash scripts/prepare-es11.sh
make -C examples/iso-cube test package
make -C examples/iso-cube run
```

`spin.dum`이 매 프레임 두 큐브의 회전각을 결정한다. 카누에서는 GPH SDK의 OpenGL ES 1.1 Common-Lite와 EGL 창을 사용한다. PC에서는 동일한 고정소수점 API로 EGL 오프스크린 표면에 그린 후 SDL에 표시한다. 이 데모는 GL 초기화에 실패하면 종료한다.

검사는 48프레임을 그려 0·6프레임의 형상 면적과 윗면 색을 확인한다. `build/cube.zip`의 game 폴더를 SD 카드 루트로 복사하고 game/cube/cube.gpe를 실행한다. 앞쪽의 큰 큐브가 작은 큐브를 가려야 한다. 아무 버튼으로 종료한다.

## Dumlet으로 장면 바꾸기

이 예제의 콘텐츠 코드는 [spin.dum](spin.dum) 하나다. `t / 3`을 `t / 2`로 바꾸면 회전이 빨라진다. 두 번째 `position`의 첫 인수를 바꾸면 작은 큐브가 좌우로 이동한다. `make run`으로 확인한다. 최초 빌드 후에는 같은 프로젝트에서 스크립트만 고치면 PC와 카누 모두 기존 실행 파일을 재사용한다. 패키지를 만들 때는 갱신한 `game.vm`도 함께 넣는다.

`SOURCES`를 지정하지 않으면 [Studio 기본 플레이어](../../runtime/iso/player.c)가 다음 함수를 제공한다. 색상은 RGB565 정수다. 렌더러는 불투명 큐브를 자동으로 묶어서 그린다.

| Dumlet 호출 | 동작 |
|---|---|
| `boxFace(face, color)` | 이후 상자의 면 색을 지정한다. 위, 앞, 오른쪽, 뒤, 왼쪽, 아래 순서로 0~5다. |
| `beginFrame(first, second, tile)` | 두 색으로 마름모 바닥을 만든다. tile이 0이면 두 번째 색으로 화면을 채운다. |
| `position(x, y, z)` | 다음 그리기 위치를 지정한다. 상자는 월드 좌표, 사각형은 화면 픽셀 좌표를 쓴다. |
| `drawBox(size, turn)` | 크기 1~1024의 상자를 그린다. 한 바퀴는 16단계다. |
| `drawRect(width, height, color)` | 화면 앞에 사각형을 그린다. 화면 밖은 자른다. |
| `present(delay)` | 화면을 표시하고 0~1000ms 대기한다. 키나 버튼 입력, 창 닫기, 오류 또는 검사 종료 시 1을 반환한다. |

이 기본 플레이어는 직교 투영 도형 예제까지 지원한다. Wick Tide의 장면 로딩과 카메라, 전투와 저장은 아직 전용 플레이어에서 처리한다.

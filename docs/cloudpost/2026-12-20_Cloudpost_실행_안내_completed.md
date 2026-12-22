# Cloudpost 실행 안내

Godot 4에서 장면을 편집하고 Dumlet으로 이동과 회전을 제어한다. Linux에서 실행하는 C 플레이어가 같은 장면과 게임 코드를 PC32와 카누 빌드에 사용한다. 아래 이미지는 Linux x86_64 플레이어가 렌더링한 프레임을 묶은 APNG다.

| Dawn · 2D | Flight · 3D |
|---|---|
| ![호수 위의 열기구](dawn.png) | ![회전하는 복엽기](flight.png) |

## Starcatch · 실시간 Dumlet 게임

![첫 별을 획득한 Godot 화면](starcatch.png)

`./cloudpost.sh play`는 [starcatch.dum](../../godot/scripts/starcatch.dum)을 컴파일하고 [Godot 장면](../../godot/starcatch.tscn)을 연다. 좌우로 움직여 별 다섯 개를 받으면 다음 라운드가 자동 시작된다. Esc로 종료한다. SDL 버전은 `./cloudpost.sh starcatch`로 실행한다.

Godot 4.4.1 Linux에서 `make godot-extension`으로 빌드를 준비한 뒤 starcatch.tscn을 F6으로 실행할 수도 있다. 스크립트를 저장하면 다음 실행에서 다시 컴파일한다. C++ 확장이 내장 DVM에 좌우 입력과 좌표를 직접 전달하고 30Hz로 게임을 갱신한다. 신뢰할 수 있는 로컬 코드만 실행한다. 기존 워커로 실행하려면 `DUMLET_BACKEND=worker ./cloudpost.sh play`를 사용한다.

motion 3은 바구니, 4는 낙하하는 별, 5~9는 점수, 10은 획득 효과, 11은 승리 표시다. PC32 및 ARM은 같은 코드를 각 플레이어의 내장 DVM에서 직접 실행한다.

## 바로 실행

```bash
cd ~/works/caanoo
./cloudpost.sh godot
```

Tab으로 Dawn, Flight, Moonwake, Starcatch를 순서대로 전환하고 Esc로 닫는다. 내부 해상도는 320×240, 기본 창은 640×480이다. 현재 환경은 Godot 4.4.1 Linux에서 Mesa llvmpipe로 검증했다. 네 샘플은 무음이다. WSL의 오디오 장치가 없어 실행기의 Godot 오디오 기본값은 Dummy다.

| 실행 경로 | Dawn | Flight |
|---|---|---|
| Godot 뷰포트 | ![Godot 열기구](godot-dawn.png) | ![Godot 복엽기](godot-flight.png) |
| WSLg 32비트 SDL 창 | ![PC 열기구](pc32-dawn.png) | ![PC 복엽기](pc32-flight.png) |

## 전체 검증과 재설치



일반 Ubuntu 터미널에서 다음 명령을 실행한다.

```bash
cd ~/works/caanoo
bash scripts/wsl-test.sh
```

- Godot 실행 경로가 없으면 [Godot 4.4.1 Linux x86_64](https://github.com/godotengine/godot/releases/tag/4.4.1-stable)와 체크섬 파일을 build/godot에 받는다. 이미 설치했다면 `GODOT=/절대경로/실행파일 bash scripts/wsl-test.sh`로 지정한다. 시스템 패키지는 변경하지 않는다.
- Godot에서 네 장면을 내보내고 각각 헤드리스 모드로 네 프레임 실행한다. 성공하면 samples의 네 .level을 갱신한다. 실패하면 포함된 .level로 남은 검사를 계속하며 전체 결과는 실패로 기록한다.
- Linux 컴파일러와 DVM, PC32 및 ARM을 빌드하고 PC32와 x86_64 플레이어의 29번째 프레임을 비교한다. 세부 로그는 build/cloud/wsl.log에 남는다.
- 네 SDL 창이 차례로 열린다. 좌우 키로 열기구를 움직이거나 비행기 회전을 바꾼다. Esc나 창 닫기로 다음 단계로 넘어간다. 자동 종료되지 않는다.

## 개별 명령

| 프로젝트 루트에서 실행 | 결과 |
|---|---|
| `./cloudpost.sh editor` | Godot 프로젝트를 열어 씬 편집 |
| `./cloudpost.sh godot` | Godot에서 네 장면 실행 |
| `./cloudpost.sh frames` | 그래픽 창으로 2D·3D 장면을 차례로 열고 320×240 뷰포트의 움직임 검사. build/cloud에 PNG 저장 |
| `./cloudpost.sh check` | Godot 없이 동봉된 장면 데이터로 DVM과 네이티브 320×240 프레임 검사, 세 .track 갱신 |
| `./cloudpost.sh export` | Godot 4 헤드리스 내보내기 후 check |
| `./cloudpost.sh dawn` | PC32 열기구. 기본 창은 2배 확대 |
| `SCALE=1 ./cloudpost.sh flight` | PC32 복엽기. 320×240 원본 크기 |
| `./cloudpost.sh arm` | 현재 .level과 .dum으로 GPH SDK 빌드 및 ELF 검사 |
| `./cloudpost.sh all` | Godot, Linux, PC32 프레임 비교, ARM 검증 후 dist/cloudpost.zip 생성. 중간 실패 시 종료 |
| `make sanitize` | ASan과 UBSan을 적용해 장면별 180프레임 실행 |

ZIP 생성에는 Python 3 표준 라이브러리가 필요하다. 일반 Linux 재구성에는 GNU Make, C++17 지원 g++, gcc, Perl과 Compress::Zlib, coreutils, file, binutils가 필요하다. PC32 빌드는 gcc-multilib, 32비트 SDL 1.2 런타임과 헤더를 사용한다. Ubuntu의 i386 개발 패키지를 설치하기 전 [기존 환경 기록](../2026-12-19_카누_개발환경_구축_working.md)의 Python 교체 주의를 확인한다. 기존 SDK 폴더가 없다면 원본 압축 파일을 warehouse에 두고 `bash setup.sh`로 준비한다. Linux의 32비트 호스트 도구 실행 지원과 libarchive-tools의 bsdtar가 필요하다. 전체 환경 구성은 [설치 안내](../../README.md#개발환경-구성)를 참고한다.

## 편집과 런타임의 차이

[Godot 프로젝트](../../godot/project.godot)를 Godot 4에서 연다. F5로 시작하고 Tab으로 장면을 바꾸며 Esc로 종료한다. F6은 현재 장면을 재생한다. Dawn, Flight, Moonwake의 편집기 실행에서는 DVM으로 미리 기록한 입력 없는 .track을 재생한다. Dumlet을 편집한 뒤 check로 갱신한다. PC32와 ARM 플레이어에서는 game.vm을 직접 해석하며 좌우 입력과 종료 상태를 매 프레임 반환한다.

- Dawn은 루트 바로 아래의 Polygon2D를 순서대로 그린다. 색상과 꼭짓점 및 변환을 저장한다. metadata/motion 값 1은 열기구, 2는 수평으로 움직이는 구름과 물결이다. 투명도와 텍스처는 지원하지 않는다.
- Flight는 MeshInstance3D의 BoxMesh와 material_override의 StandardMaterial3D 기본색을 사용한다. 모서리 좌표를 1/1000 단위 정수로 저장한다. 카메라와 조명은 플레이어에서 고정한다. Godot 뷰포트와 조명 및 색감이 다를 수 있다.
- 샘플 전용 포맷은 장면당 최대 512개 도형, 다각형당 최대 64개 점, 좌표 절댓값 16000까지다. 복잡한 메시나 장면 계층은 대상에 포함되지 않는다.
- 샘플 코드는 [dawn.dum](../../samples/dawn.dum) 및 [flight.dum](../../samples/flight.dum)에 있다. 55번 외부 함수 frame이 그래픽과 입력을 담당한다. 플랫폼마다 장면 파일과 VM 파일은 같고 실행 파일만 다르다.
- 이식한 컴파일러와 DVM의 구성은 [로컬 의존성](../../vendor/README.md)에 기록했다.

## 카누 실기 확인

빌드로 생성한 `dist/cloudpost.zip`을 SD 카드 루트에 풀면 game/dawn, game/flight, game/moonwake 및 game/starcatch 폴더가 생긴다. 기존 game 폴더가 있으면 네 하위 폴더만 복사한다. 각 .gpe 옆에 game.vm과 scene.level을 유지한다. 기기의 파일 탐색기로 각각 실행해 색상, 애니메이션, 좌우 조작, 버튼 종료를 확인한다. 첫 번째 버전은 SDL 1.2 소프트웨어 렌더링을 사용하며 실기 속도, 조이스틱 매핑, 메뉴 등록은 미검증이다.

## Moonwake · 달빛 항해

![Godot에서 실행한 Moonwake](moonwake.png)

`./cloudpost.sh moonwake`로 PC32 미리보기를 실행한다. 좌우 방향키로 범선을 움직이고 Esc로 종료한다. [Dumlet 소스](../../samples/moonwake.dum)와 [Godot 장면](../../godot/moonwake.tscn)을 편집한 후 `./cloudpost.sh all`로 갱신한다.

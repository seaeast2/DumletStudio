# Dumlet Studio · Linux x86_64

설치 폴더의 bin 디렉터리에서 아래 명령을 실행하세요. 작업 폴더는 새로 생성되며 기존 폴더를 덮어쓰지 않습니다.

```bash
./dumlet-studio init ~/CaanooGame
./dumlet-studio editor ~/CaanooGame
./dumlet-studio play ~/CaanooGame
./dumlet-studio check ~/CaanooGame
./dumlet-studio pc32 starcatch ~/CaanooGame
./dumlet-studio build ~/CaanooGame
```

- 편집기에서 godot/starcatch.tscn이나 movers.tscn을 열고 F6으로 실행합니다. 직접 실행할 때도 위 런처를 사용해야 컴파일러 위치가 전달됩니다. 신뢰하는 프로젝트만 여세요.
- godot/scripts와 samples의 Dumlet 게임 파일, Godot 장면을 편집할 수 있습니다. bindings에는 노드 API 선언과 공통 진입 코드가 있습니다.
- check는 Starcatch와 Movers를 화면 없이 10프레임씩 실행합니다. build는 Cloudpost 네 장면을 대상으로 게임을 컴파일하고 동작 기록과 dist/cloudpost.zip을 갱신합니다. ZIP을 SD 카드에 풀어 사용하세요. 여러 노드의 독립 스크립트는 Godot 미리보기용입니다.
- pc32에서는 dawn, flight, moonwake, starcatch 중 하나를 선택할 수 있습니다. Ubuntu의 libsdl1.2debian:i386 런타임이 필요합니다.
- 카누의 기본 플레이어는 미리 빌드되어 있습니다. C/C++ 작업에는 동봉된 GPH SDK와 ARM 컴파일러를 사용할 수 있습니다. SDK 문서는 GPH_SDK/docs 아래에 있습니다.

```bash
./dumlet-studio sdk
./dumlet-studio sdk arm-gph-linux-gnueabi-gcc --version
./dumlet-studio sdk bash
# 위 셸 안에서 사용자 C 코드를 빌드하는 예
"$CC" --sysroot="$SYSROOT" -mcpu=arm926ej-s -msoft-float main.c -o mygame.gpe
exit
```

Ubuntu 24.04 amd64, 32비트 x86 실행 지원과 libc6-i386, Python 3, GNU coreutils가 필요합니다. 편집기에는 그래픽 환경과 OpenGL 드라이버도 필요합니다. 설치 폴더를 지우면 도구가 제거됩니다. 게임 폴더는 별도로 보관하세요.

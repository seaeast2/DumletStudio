# Dumlet Studio

Godot에서 장면을 편집하고 [Dumlet](https://github.com/seaeast2/dumlet)으로 게임 로직을 작성하는 레트로 게임 개발 도구입니다. 첫 지원 대상은 320×240 화면을 사용하는 GPH Caanoo입니다.

[Linux 설치판](#linux-설치판) · [설치 프로그램 만들기](#설치-프로그램-만들기) · [개발환경 구성](#개발환경-구성) · [Godot에서 플레이하기](#godot에서-플레이하기) ·
[Wick Tide를 카누에 Wi-Fi로 전송하기](docs/3d/2026-12-20_Dumlet_Link_앱_전송과_디버깅_completed.md)

![Godot 2D 편집기에서 Moonwake의 등대와 돛단배를 배치한 장면](docs/screenshots/moonwake-editor.png)

**Moonwake · 달빛 항해** — 설치판에 포함된 예제를 열어 카누의 320×240 화면을 250%로 확대한 모습입니다. 왼쪽 장면 트리에서 노드를 선택하고 오른쪽 Inspector에서 위치와 속성을 조정합니다.

## Linux 설치판

Ubuntu 24.04 x86_64에서 저장소 루트로 이동해 일반 사용자로 **한 번만** 실행하세요. 설치 파일은 `dist/` 안에 생성됩니다.

```bash
cd ~/works/caanoo
bash dist/DumletStudio-0.1.0-linux-x86_64.run
```

설치 프로그램이 누락된 시스템 패키지를 준비하고 Studio를 `~/.local/opt/dumlet-studio`에 설치합니다. 시스템 패키지가 부족할 때만 인터넷 연결과 sudo 암호가 필요할 수 있습니다. 설치 파일 자체는 sudo로 실행하지 마세요.

기본 게임을 `~/CaanooGame`에 만들고 실행 검사를 마치면 그래픽 환경에서 편집기가 열립니다. 기존 게임 폴더가 있으면 `~/CaanooGame-2`처럼 빈 이름을 찾습니다. Studio 설치 경로가 이미 있으면 덮어쓰지 않고 중단합니다.

설치 전에는 `bash DumletStudio-0.1.0-linux-x86_64.run --version`으로, 설치 후에는 새 터미널에서 `dumlet-studio --version`으로 버전을 확인할 수 있습니다.

다음부터는 앱 메뉴나 바탕화면의 **Dumlet Studio**를 여세요. 데스크톱 환경에 따라 바로가기를 우클릭해 실행을 허용해야 할 수 있습니다. 새 Bash 터미널에서도 `dumlet-studio`를 사용할 수 있도록 `~/.local/bin`에 링크를 만들고 `~/.profile`과 `~/.bashrc`에 PATH 설정을 추가합니다. 기존 명령 링크와 바로가기는 덮어쓰지 않습니다.

### 선택 사항

- 배포 파일을 확인하려면 같은 폴더에 체크섬을 두고 설치 전에 `sha256sum -c DumletStudio-0.1.0-linux-x86_64.run.sha256`을 실행하세요.
- 별도 경로에 도구만 풀려면 `bash DumletStudio-0.1.0-linux-x86_64.run /새/설치경로`를 사용하세요. 이 경우 시스템 패키지, 프로젝트, 바로가기, PATH를 직접 준비합니다.
- 카누용 ZIP을 만들려면 새 터미널에서 실제 게임 폴더로 이동해 빌드하세요.

```bash
cd "$HOME/CaanooGame"
dumlet-studio build
```

결과물은 게임 폴더의 `dist/cloudpost.zip`입니다. 네 장면의 데이터를 새로 내보내고 게임 코드를 컴파일한 후 미리 빌드한 ARM 플레이어와 묶습니다. 직접 C/C++로 개발할 때는 `dumlet-studio sdk bash`로 SDK 환경을 사용할 수 있습니다. [설치판 명령 안내](packaging/README.ko.md)도 참고하세요.

| Starcatch · 별 받기 | Moonwake · 달빛 항해 |
|---|---|
| ![Starcatch](docs/cloudpost/starcatch.png) | ![Moonwake](docs/cloudpost/moonwake.png) |

설치판에는 Godot 4.4.1, Dumlet 컴파일러와 VM, GDExtension, PC32·ARM 플레이어, Linux용 GPH SDK 10.08 전체와 ARM GCC/G++ 4.2.4가 포함됩니다. Studio의 구현 소스, Git 이력과 로컬 설정은 제외합니다. SDK 원본의 헤더·예제 및 사용자가 수정할 게임 템플릿과 노드 바인딩은 유지합니다. 설치판에 Windows SDK와 별도 강의 자료는 들어가지 않습니다.

32비트 x86 실행을 지원하는 Linux와 기본 Bash, tar, gzip, GNU coreutils가 필요합니다. 게임 폴더는 설치 폴더와 별도로 유지됩니다.

## 설치 프로그램 만들기

개발자가 수정한 Studio를 다른 PC에 배포할 때 사용합니다. 아래 명령은 **소스 저장소 루트**에서 실행하세요. 게임 하나를 SD 카드에 담으려면 게임 폴더에서 `dumlet-studio build`를 실행하세요.

### 1. 빌드 환경 준비

Ubuntu 24.04 x86_64 또는 WSL2에서 [개발환경 구성](#개발환경-구성)을 따라 소스와 Dumlet 서브모듈을 준비합니다. 전체 백업을 복원했다면 SDK 원본이 이미 `warehouse/`에 있습니다. 새로 구성한다면 Linux SDK 원본을 `warehouse/GPH_SDK-10.08-Linux.7z`에 넣으세요.

```bash
sudo apt-get update
sudo apt-get install --no-remove libarchive-tools
./setup-dev.sh
```

이미 설정을 마친 PC에서는 이 단계를 생략할 수 있습니다. 설치판 생성 시에는 SDK가 설치되어 있어도 **원본 7z 파일과 `bsdtar`**가 필요합니다. [생성 스크립트](scripts/make-installer.sh)가 원본의 SHA-256을 확인하고, 임시 폴더에 새로 푼 SDK의 ARM GCC로 카누용 플레이어를 빌드합니다.

### 2. 설치 파일 생성 및 검증

배포 버전은 저장소 루트의 [VERSION](VERSION)에서 관리합니다. 새 버전을 만들 때 이 파일의 숫자만 바꾸세요. 설치 파일명과 체크섬, 설치 화면, 동봉된 안내서와 런처에 같은 버전이 표시됩니다. 아래 파일명은 0.1.0 기준입니다.

```bash
make installer &&
  make test-installer &&
  (version=$(cat VERSION) && cd dist && sha256sum -c "DumletStudio-$version-linux-x86_64.run.sha256")
```

`make installer`는 `bash scripts/make-installer.sh`를 실행합니다. 같은 버전으로 다시 빌드하면 해당 버전의 설치 파일과 체크섬만 교체됩니다.

[설치 검사](tests/installer.sh)는 임시 경로에 설치한 뒤 동봉된 ARM 컴파일러로 SDL 앱을 빌드합니다. 샘플을 수정했을 때 게임 바이트코드가 바뀌는지, 문법 오류가 발생하면 기존 ZIP이 유지되는지도 확인합니다. 마지막에 `DumletStudio-0.1.0-linux-x86_64.run: OK`가 표시되면 아래 두 파일을 함께 전달하세요.

| 배포 파일 | 용도 |
|---|---|
| `dist/DumletStudio-0.1.0-linux-x86_64.run` | Godot, Dumlet 도구, 샘플, GPH SDK와 ARM 크로스 컴파일러를 포함한 설치 프로그램 |
| `dist/DumletStudio-0.1.0-linux-x86_64.run.sha256` | 설치 전 파일 손상 여부를 확인하는 체크섬 |

받는 PC에서는 [Linux 설치판](#linux-설치판) 절차를 따릅니다. 공개 배포 전에는 SDK와 동봉된 제3자 구성요소의 라이선스를 확인하세요.

## 개발환경 구성

Ubuntu 24.04 LTS **x86_64**를 사용하는 Linux PC와 WSL2용입니다. GPH SDK의 ARM 컴파일러 자체가 32비트 x86 프로그램이므로 커널에서 i386 실행을 지원해야 합니다. 실행 권한과 심볼릭 링크가 유지되는 Linux 파일 시스템의 공백 없는 경로를 사용하세요. WSL에서는 `~/works/caanoo`를 권장합니다.

### 전체 백업에서 복원하기

`.tar.gz`와 `.tar.gz.sha256`을 같은 폴더에 복사합니다. 아래의 파일명은 실제 백업 이름으로 바꾸세요. 압축은 기존 프로젝트와 섞이지 않게 새 폴더에 풉니다.

```bash
archive=caanoo-YYYYMMDD-HHMMSS.tar.gz
sha256sum -c "$archive.sha256" &&
  mkdir -p ~/works &&
  restore=$(mktemp -d ~/works/restore.XXXXXXXX) &&
  tar -xzf "$archive" -C "$restore" &&
  cd "$restore/caanoo" &&
  ./setup-dev.sh
```

백업에는 작업 중인 소스, Git 이력과 Dumlet 서브모듈, SDK 원본, 설치된 도구와 빌드 캐시가 들어 있습니다. 복원 직후에는 서브모듈을 다른 버전으로 바꿀 필요가 없습니다. 내장 DVM은 Dumlet의 `main`에 통합되어 있습니다. Studio에서 검증한 커밋은 `git ls-tree HEAD vendor/dumlet`으로 확인할 수 있습니다. 필요하면 [서브모듈 복원 절차](vendor/README.md)를 참고하세요.

**인터넷이 없는 경우** 위 마지막 명령을 `./setup-dev.sh --offline`으로 바꾸세요. 이 모드는 APT 설치, Git 가져오기, Godot 및 godot-cpp 다운로드를 생략합니다. Ubuntu 시스템 패키지와 커널은 폴더 백업에 포함되지 않습니다. 새 PC에서 필요한 패키지가 빠져 있다면 먼저 네트워크에 연결해 일반 모드로 설치하세요.

### 새 저장소에서 준비하기

Git에 올린 버전만 복제됩니다. 로컬 변경과 `warehouse/`는 전체 백업에만 있습니다. 아래 명령은 내장 DVM과 설치 스크립트가 포함된 버전을 사용할 때 적용됩니다.

```bash
git clone --recurse-submodules https://github.com/seaeast2/DumletStudio.git caanoo
cd caanoo
mkdir -p warehouse
cp /path/to/GPH_SDK-10.08-Linux.7z warehouse/
./setup-dev.sh
```

`/path/to/`는 보관한 Linux SDK의 실제 위치로 바꾸세요. Windows 설치 파일과 강의 자료는 빌드에 필요하지 않습니다. Godot 또는 SDK 없이 기본 샘플만 검사하려면 기존 [시작하기](#시작하기) 절차를 사용하세요.

### 자동 설치와 확인

[setup-dev.sh](setup-dev.sh)는 일반 사용자로 실행합니다. 새 PC에서는 인터넷과 sudo 권한이 필요합니다. 스크립트 전체를 sudo로 실행하지 마세요.

1. 필요한 경우 i386 아키텍처를 등록하고 누락된 패키지를 APT로 설치합니다. 기존 패키지를 제거해야 하면 중지합니다.
2. `probe.sh`로 i386 실행을 검사합니다. `setup.sh`가 Linux SDK의 SHA-256을 확인하고 `bsdtar`로 압축을 풀어 ARM 테스트 앱을 만듭니다.
3. PC32용 SDL 1.2 헤더가 없으면 `libsdl1.2-dev:i386` 패키지에서 헤더만 꺼냅니다. 시스템 전체에 이 개발 패키지를 설치하면 Python 등 다른 패키지가 교체될 수 있습니다.
4. Godot 4.4.1과 godot-cpp 4.4.1을 준비합니다. 보관된 `build/godot/godot.zip`과 `build/gcpp.tar.gz`는 재설치에 사용하므로 보존하세요.
5. `./cloudpost.sh all`로 Godot 내보내기, 네 장면의 PC32·오프라인 프레임 비교, ARM ELF 및 SD 카드 ZIP을 검사합니다. 성공하면 `dist/Screen.gpe`와 `dist/cloudpost.zip`이 생성됩니다. 그래픽 환경에서 `./cloudpost.sh play`로 동작을 확인하세요.

| 중단 위치 | 확인할 사항 |
|---|---|
| APT 또는 i386 검사 | Ubuntu 저장소의 universe와 i386 지원을 확인합니다. `bash probe.sh`가 실패하면 32비트 실행을 지원하는 커널이 필요합니다. |
| SDK 검사 | `warehouse/GPH_SDK-10.08-Linux.7z`의 원본을 복구합니다. 시스템의 7zip은 SDK의 일부 심볼릭 링크를 거부할 수 있어 `libarchive-tools`를 사용합니다. |
| Godot 검사 | `GODOT`을 지정했다면 Linux용 4.4.1 실행 파일의 절대 경로인지 확인합니다. 화면이 필요한 편집기와 게임은 Linux 데스크톱 또는 WSLg에서 실행합니다. |

### 전체 폴더 다시 백업하기

편집기와 빌드를 종료하고 프로젝트 루트에서 실행합니다.

```bash
./scripts/backup.sh
```

상위 폴더에 `caanoo-날짜-시각.tar.gz`와 `.sha256`을 생성합니다. 폴더 이름을 바꿨다면 압축 파일명과 복원 경로도 그 이름을 따릅니다. 두 파일을 함께 별도 저장장치에 복사하세요. 숨김 파일과 Git에서 무시하는 개인 설정도 포함하므로 공개 배포 전에 반드시 내용을 확인하세요.

## 시작하기

Ubuntu 24.04 x86_64와 WSL2에서 개발했습니다. 기본 검사는 GPH SDK나 Godot 없이 실행할 수 있습니다. GNU Make, C++17 지원 g++, gcc, Python 3, Perl과 Compress::Zlib이 필요합니다.

```bash
git clone --recurse-submodules https://github.com/seaeast2/DumletStudio.git
cd DumletStudio
./cloudpost.sh check
```

`./cloudpost.sh check`는 서브모듈에서 Linux용 Dumlet 컴파일러와 DVM을 빌드하고 네 샘플의 렌더링과 Starcatch의 게임 규칙을 검사합니다.

이미 복제한 저장소에서는 다음 명령으로 Studio가 지정한 Dumlet 버전을 받습니다. 이후 `git pull`로 Studio를 갱신한 뒤에도 같은 명령을 실행하세요.

```bash
git submodule update --init --recursive
```

## Godot에서 플레이하기

Linux용 Godot 4.4.1을 프로젝트 안에 설치하려면 다음 명령을 사용합니다. 다운로드에는 curl, SHA-512 검사 도구와 Perl의 IO::Uncompress::Unzip이 필요합니다. 이미 Godot 4.4.1이 있다면 `GODOT` 환경 변수에 실행 파일의 절대 경로를 지정해도 됩니다.

```bash
bash scripts/get-godot.sh
./cloudpost.sh play
```

**Starcatch**에서 좌우 방향키로 별 다섯 개를 받고 Esc로 종료합니다. 에디터를 열려면 `./cloudpost.sh editor`를 사용합니다.

![Starcatch의 루트 노드를 선택한 2D 편집기와 Inspector의 Script 속성](docs/screenshots/starcatch-editor.png)

`starcatch.tscn`을 열고 왼쪽 **Starcatch** 노드 옆의 스크립트 아이콘을 누르면 [starcatch.dum](godot/scripts/starcatch.dum)이 열립니다. `draw_pose()`에서 `pose()`로 바구니와 떨어지는 별의 위치를 바꿉니다. 코드를 저장하고 F6을 누르면 현재 장면에서 변경 사항을 확인할 수 있습니다.

![Godot의 Script 탭에서 starcatch.dum의 별 이동과 점수 표시 코드를 편집하는 모습](docs/screenshots/dumlet-script.png)

Godot에서 Starcatch와 Movers를 실행하면 C++ GDExtension이 게임 프로세스에 내장한 DVM을 직접 호출합니다. Dumlet 노드의 갱신에는 GDScript VM이나 소켓 통신이 필요하지 않습니다. 다른 세 샘플의 Godot 미리보기는 DVM이 미리 기록한 동작을 재생합니다. SDL 플레이어는 네 샘플 모두에서 DVM을 직접 실행합니다.

### Node2D에 Dumlet 연결하기

Linux x86_64에서 `make godot-extension`은 godot-cpp의 `godot-4.4.1-stable` 소스를 받아 SHA-256을 확인하고 확장과 호스트 플레이어를 빌드한 뒤 최초 스캔을 실행합니다. curl, tar, Python 3, GNU coreutils와 C++17이 필요합니다. `./cloudpost.sh editor`에서도 자동으로 준비합니다.

1. `res://movers.tscn`을 열고 F6으로 두 화살표가 움직이는지 확인합니다.
2. 새 Node2D를 추가하고 스크립트 연결 창에서 Dumlet을 선택한 뒤 외부 파일을 만듭니다. 기존 파일은 Inspector의 Script에 `res://scripts/mover.dum`을 지정합니다.
3. 내장 편집기에서 저장하고 F6을 누릅니다. 노드를 처음 준비할 때 `dumletc --verify-ir --opt=2 --regalloc=linear`로 디스크의 소스를 최적화 컴파일합니다. 오류 위치는 출력 창에서 확인합니다.

`ready()`는 처음 한 번, `process(int delta_us)`는 갱신마다, `exit_tree()`는 정상 종료 시 호출됩니다. `node_x`와 `node_y`는 로컬 정수 픽셀 좌표입니다. `key`는 왼쪽 1, 오른쪽 2, 그 외 0입니다. [예제](godot/scripts/mover.dum)와 [공통 선언](extensions/dumlet/api.dum)을 참고하세요. 별도의 main 함수는 작성하지 않습니다.

같은 장면에서 같은 파일을 연결한 노드들은 컴파일 결과를 공유합니다. 전역 변수, 문자열, 힙과 스택은 노드마다 독립적입니다. 새 노드를 준비할 때 원본이나 간접 import 등 입력이 달라졌으면 다시 컴파일합니다. 실행 중인 노드에는 다음 실행부터 변경이 반영됩니다.

**신뢰하는 로컬 코드만 실행하세요.** 내장 DVM은 게임과 주소 공간을 공유합니다. 컴파일 제한은 10초입니다. 무한 반복 등으로 실행 한도를 넘긴 노드는 중지됩니다. 문제가 생기면 아래 명령으로 노드마다 별도 프로세스를 쓰는 기존 방식을 선택할 수 있습니다. 편집기에서 F6을 쓸 때는 편집기를 다시 시작하세요.

```bash
DUMLET_BACKEND=worker ./cloudpost.sh play
DUMLET_BACKEND=worker ./cloudpost.sh editor
```

| 검사 명령 | 확인하는 내용 |
|---|---|
| `make test-dvm-embed` | ASan·UBSan을 사용한 중단·재개, 상태 분리와 오류 처리 |
| `make test-dumlet-godot` | 두 실행 방식의 저장·재실행, 오류 복구, Starcatch 650틱 비교와 내장 모드 수명 검사 |
| `make test-dumlet-editor` | 임시 프로젝트에서 스크립트 생성·저장·현재 장면 실행·중지. 그래픽 환경 필요 |
| `make bench-dumlet-godot` | 두 방식의 노드 수별 지연 시간과 메모리 비교. 원시 측정과 요약은 `build/cloud/bench/`에 저장 |

오류 복구 검사 중에는 의도한 문법 오류와 실행 한도 초과 진단이 출력됩니다. 성능을 비교할 때는 다른 Godot 실행과 빌드를 종료하세요. [측정 결과와 실행 한도](docs/2026-12-20_Godot_Dumlet_내장_VM_성능_개선_completed.md#구현-및-검증-기록)를 참고하세요.

2D 네이티브 내보내기는 현재 Starcatch처럼 루트 한 곳에 연결한 스크립트를 지원합니다. 경로를 바꾸면 `samples/starcatch.nodes`도 갱신하세요. `./cloudpost.sh export`가 장면과 목록의 차이를 검사합니다.


## 쿼터뷰 3D 프로젝트

[Godot과 Dumlet으로 새 게임 만들기](docs/3d/2026-12-20_08_Godot_Dumlet_게임_제작_안내_completed.md)에서 프로젝트 생성, 장면 편집, 게임 규칙 작성과 SD 배포를 안내합니다. Wick Tide와 Beacon, 두 큐브는 같은 PC32·ARM 플레이어를 사용합니다.

```bash
# Studio 소스 트리에서 엔진을 최초 준비할 때
make studio-players
# 프로젝트마다 새 폴더를 지정합니다.
make new-3d PROJECT="$HOME/works/caanoo-projects/beacon"
make -C "$HOME/works/caanoo-projects/beacon" editor
make -C "$HOME/works/caanoo-projects/beacon" package
```

다른 Linux PC로 제작 도구를 옮길 때는 `make studio-content-kit`으로 `build/studio3d-kit.zip`을 만듭니다. 이 키트와 Godot, PC32 런타임이 있으면 네이티브 컴파일러와 GPH SDK 없이 게임 내용을 바꾸고 패키징할 수 있습니다. [실측과 변경 검증](docs/3d/2026-12-20_08_Dumlet_전용_게임_제작_completed.md)도 참고하세요.

[3D 확장 로드맵과 여덟 개발 계획](docs/3d/2026-12-20_3D_확장_로드맵_completed.md)에서 단계별 편집 기능과 검증 기준을 확인할 수 있습니다.
[Godot 3D 레벨 편집 실습](docs/3d/2026-12-20_01_3D_레벨_편집_실습_completed.md)에서는 등불 부두에 적과 NPC를 배치하고, 문을 여는 발판과 다음 전장으로 향하는 출구를 연결합니다.

[스켈레탈 애니메이션 사용법과 영상](docs/3d/2026-12-20_02_스켈레탈_애니메이션_사용법_completed.md)에서 세 직업의 동작을 확인하고 Player Inspector와 AnimationPlayer 사용법을 살펴보세요.

[경량 물리 및 충돌 편집](docs/3d/2026-12-20_03_충돌_편집과_시험_completed.md)에서 77번 시험 전장의 문을 열고 이동·사격과 센서 이벤트를 확인할 수 있습니다.

[파티클 제작과 시연 영상](docs/3d/2026-12-20_04_파티클_만들기_completed.md)에서 횃불을 움직이고 검 끝과 활시위에 효과를 붙여 보세요.

[조명과 그림자 편집](docs/3d/2026-12-20_05_횃불과_접촉_그림자_completed.md)에서 낮과 황혼, 동굴을 비교하고 횃불과 점광원을 배치해 보세요.

[자동 LOD 제작과 비교 영상](docs/3d/2026-12-20_06_화면_크기에_맞춘_자동_LOD_completed.md)에서 GLB를 변환하고 Inspector에서 거리별 품질을 조절할 수 있습니다.

[Godot 노드와 Dumlet 클래스 연동](docs/3d/2026-12-20_07_Godot_노드와_Dumlet_클래스_실습_completed.md)에서 같은 클래스에 서로 다른 HP와 문을 지정하고 두 경비병의 봉인을 풀어 보세요.

소스 트리에서 [OpenGL ES 1.1 큐브 데모](examples/iso-cube/README.md)를 실행하려면 아래 명령을 사용하세요. Ubuntu 24.04의 기본 Mesa에서 ES 1.1 컨텍스트 생성이 실패할 때는 데모 문서의 별도 Mesa 준비 절차를 따르세요.

```bash
make -C examples/iso-cube test package
make -C examples/iso-cube run
```

[콘텐츠 프로젝트 빌드](runtime/iso/content.mk)는 PC32와 ARM에서 같은 Dumlet 바이트코드와 정수 좌표 메시를 사용합니다. [3D 장면 내보내기](runtime/iso/scene.gd)는 Godot에서 편집한 모델의 위치, Y축 회전과 균일 배율을 기기용 바이너리로 변환합니다. 프로젝트에서 `make editor`로 Godot을 열고 장면과 코드를 저장한 다음 **Project → Tools → Dumlet 3D** 메뉴에서 실행 또는 패키징을 선택하세요. 3D 도구는 소스 트리와 별도 제작 키트에서 제공하며 기존 Linux 설치판은 2D 샘플을 제공합니다.

## 카누용 빌드

카누용 빌드에는 별도로 확보한 GPH Linux SDK와 32비트 실행 환경이 필요합니다. 원본 파일을 `warehouse/GPH_SDK-10.08-Linux.7z`에 놓고 `bash setup.sh`로 준비한 뒤 `./cloudpost.sh arm`을 실행합니다. 전체 PC32 비교 검사와 SD 카드 ZIP 생성은 [Cloudpost 실행 안내](docs/cloudpost/2026-12-20_Cloudpost_실행_안내_completed.md)를 참고하세요.

Godot과 PC에서 실행을 확인하고 ARM 실행 파일 형식을 검사했습니다. 카누 실기 동작은 아직 확인하지 못했습니다.

## 저장소 구성

| 경로 | 내용 |
|---|---|
| `godot/` | 편집 가능한 장면, 미리보기, 내보내기 도구 |
| `samples/` | Dumlet 스크립트와 SDK 없이 검사할 수 있는 장면 데이터 |
| `runtime/` | DVM 호스트와 소프트웨어 2D·3D 렌더러 |
| `scripts/`, `tests/` | 빌드, 패키징, 동작 검사 |
| `vendor/` | [Dumlet 서브모듈과 RapidJSON](vendor/README.md) |
| `docs/` | 실행 방법, 화면 예시, 개발 기록 |

`warehouse/`, `build/`, `dist/`는 로컬 전용입니다. SDK, 펌웨어, 빌드 결과물, Godot 실행 파일은 저장소에 포함하지 않습니다.

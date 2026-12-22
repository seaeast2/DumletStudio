# Dumlet Link로 카누 앱 전송 및 디버깅

PC와 카누를 같은 신뢰할 수 있는 Wi-Fi에 연결하세요. PC는 카누에 표시된 IPv4 주소의 TCP 38270 포트로 접속합니다. 카누에서 GAME → Dumlet Link를 열고 대기 화면을 유지하세요. 공유기 포트를 열 필요가 없습니다.

## 기존 카드를 v2로 갱신하기

기존 PC와 페어링한 카드가 Windows의 E 드라이브에 있으면 Studio 저장소 루트에서 아래 명령을 실행합니다.

```bash
make update-link DRIVE=E PROBE=1
```

이 명령은 키가 일치하는 이동식 FAT 카드에서 기존 수신기를 같은 폴더의 `receiver-*.bak`으로 보관하고 새 수신기를 검증합니다. 기존 게임과 페어링 키를 유지합니다. `PROBE=1`은 독립 실행용 GLES 샘플도 설치합니다. 이미 다른 버전의 샘플이 있으면 옵션을 빼고 나중에 Wi-Fi로 업데이트하세요. 카드를 안전하게 제거한 뒤 카누에 꽂습니다. Link v2에서 X로 앱을 바꾸고 A로 실행합니다. B는 Link 종료입니다. 기본 선택은 Wick Tide입니다.

## 앱 보내기

```bash
make link-probe
python3 scripts/dumlet_link.py --app gles-probe --debug build/link/gles-probe.gpe
python3 scripts/dumlet_link.py --app my-game --no-start my-game.zip
```

- 기본 동작은 설치 후 실행입니다. `--no-start`는 설치만 하고 `--wait`는 앱의 종료 코드를 PC로 돌려줍니다. 대기 중 네트워크 읽기 제한은 120초입니다. 주소를 바꿀 때는 `--host`를 사용합니다.
- 단일 ARM32 리틀 엔디언 ELF 파일은 확장자를 `.gpe`로 지정합니다. ZIP은 루트에 `app.gpe`와 최대 31개 리소스를 둡니다. 빈 파일은 허용하지 않습니다. 파일 하나당 8MiB, 전체 16MiB까지입니다.
- 앱 ID는 영문 소문자와 숫자로 시작하며 소문자, 숫자, 밑줄, 하이픈을 합쳐 24자까지 쓸 수 있습니다. 파일 경로는 95자 이내의 상대 경로입니다. 각 이름은 영문, 숫자, 밑줄로 시작하고 점과 하이픈도 사용할 수 있습니다. 점으로 끝나는 이름과 대소문자만 다른 중복 경로는 피하세요.
- 수신기는 `GAME/DumletLink/apps/<ID>/`를 작업 폴더로 사용합니다. 같은 ID를 다시 보내면 해시가 달라진 파일만 교체합니다. 패키지에서 빠진 기존 파일은 유지합니다. 세이브 파일을 패키지에 포함하면 같은 이름의 파일을 덮어쓰므로 주의하세요.
- 실행 앱은 카누에서 일반 네이티브 앱 권한을 갖습니다. 앱별 폴더는 설치 위치를 분리합니다. 신뢰할 수 있는 앱만 전송하세요.

## 디버그 콘솔

`--debug`는 실행 시 `DUMLET_DEBUG=1`을 설정합니다. 앱의 표준 출력과 표준 오류가 같은 스트림으로 PC에 도착합니다. PC의 표준 입력은 실행 앱의 표준 입력으로 전달됩니다. 앱은 출력 버퍼를 비우고 명령을 직접 처리해야 합니다. 일반 실행 로그는 `GAME/DumletLink/app-launch.log`에 기록됩니다. 디버그 연결을 닫아도 앱이 계속 실행될 수 있습니다.

샘플은 GPH 창 크기와 EGL 조회 결과를 비교하고 GL 공급사, 렌더러, 버전 및 화면 교체 횟수를 출력합니다. EGL 조회 전에 넣은 -111과 -222가 남아 있으면 드라이버가 출력값을 쓰지 않은 것입니다. 화면에는 남색 배경 위에 삼색 삼각형이 회전해야 합니다. 일반 실행은 10초, 디버그 실행은 최대 60초입니다.

| 입력 | 동작 |
|---|---|
| `status` | GL 문자열과 성공한 화면 교체 횟수 |
| `query` | EGL과 GPH 창 크기 재조회 |
| `quit` | 샘플 종료 후 Link로 복귀 |

샘플의 종료 코드 10~15는 창·디스플레이·구성·표면·컨텍스트·창 크기 단계의 오류입니다. 16은 GL 오류, 17은 화면 교체 실패, 18은 디버그 입력 설정 오류입니다. 19~22는 EGL 연결 해제와 컨텍스트·표면·디스플레이 종료 오류입니다. 종료 코드 0만으로 실제 화면이나 하드웨어 가속을 확인할 수는 없습니다.

## 2026-12-21 카누 실기 확인

Link v2에서 삼각형이 회전했고 887회 화면 교체 후 `EGL terminated`까지 출력됐습니다. 이후 검은 화면에서 대기 화면으로 돌아오지 않았습니다. v2.1은 앱 종료 코드를 먼저 전송하고 수신기를 새로 시작합니다. 앱 실행과 복귀 단계는 `GAME/DumletLink/link-run.log`에 남습니다.

v2.1에서 위 디버그 명령으로 샘플을 실행한 뒤 `status`, `query`, `quit`을 전송했습니다. 실기에서 삼각형 회전과 Link 화면 복귀를 확인했습니다. PC는 301회 화면 교체, EGL 종료, 앱 종료 코드 0을 수신했습니다. 3초 뒤 같은 앱에 `--no-start`로 재접속해 설치 응답을 확인했습니다.

```text
vendor=MagicEyes renderer=VR3520F version=OpenGL ES-CM 1.1
eglQuerySurface ok=1,1 size=-111x-222 (sentinels -111,-222) GPH=320x240
```

카누의 EGL 조회는 성공을 반환하면서 출력 변수를 그대로 두었습니다. 샘플은 GPH 창 크기를 사용했습니다. 이 검증 범위는 독립 GLES 샘플과 Link입니다. Wick Tide의 기본 실행 경로와 렌더링 성능은 따로 측정해야 합니다.

## SD 카드에 처음 설치하기

Studio 소스 개발환경과 PC용 libsodium이 필요합니다. Ubuntu에서는 Python과 같은 아키텍처의 `libsodium23`을 설치하세요. 첫 빌드에서 ARM용 libsodium 소스를 내려받아 SHA-256을 확인하고 정적으로 링크합니다.

```bash
cd ~/works/caanoo
export WICK_ZIP="$HOME/works/caanoo-projects/caanoo-diablo/dist/wick-tide.zip"
make -C ~/works/caanoo-projects/caanoo-diablo package
make link-sd CAANOO_IP=192.168.200.200
```

`build/link/private/DumletLink-SD.zip`에 게임과 수신기가 들어 있습니다. `WICK_ZIP`을 생략하면 수신기만 포함합니다. **개인 연결 키가 들어 있으므로 ZIP이나 카드의 pair.key를 공유하지 마세요.** PC에서는 `~/.config/dumlet-studio/link.key`를 보관하세요. 같은 PC에서 다시 만들면 기존 키를 사용합니다.

- WSL에서는 SD 카드 드라이브 문자를 확인한 뒤 같은 셸에서 `make install-link DRIVE=E`를 실행하세요. 기존 GAME 폴더가 있는 이동식 FAT 또는 FAT32 카드를 대상으로 합니다. 새 카드에 GAME을 만들려면 `CREATE_GAME=1`을 추가합니다. 대상 폴더나 메뉴 파일이 이미 있으면 설치를 중단합니다.
- 네이티브 Linux에서는 ZIP 안의 GAME 폴더 내용을 SD 카드의 GAME에 복사하세요. 기존 DumletLink나 wick 폴더를 덮어쓰지 마세요.
- 카드를 안전하게 제거하고 카누에 넣습니다. **GAME → Dumlet Link**를 실행하세요. 파일 탐색기에서는 `GAME/DumletLink/Link.gpe`를 실행합니다. 게임도 함께 설치했다면 Wi-Fi 없이 A로 플레이하거나 **GAME → Wick Tide**에서 바로 실행할 수 있습니다. 파일 탐색기에서는 `GAME/wick/Play.gpe`를 사용하세요.

게임 포함 설치본은 카누 펌웨어의 기본 경로에 그래픽 라이브러리가 없으면 `GAME/wick/lib`의 GPH SDK 사본을 사용합니다. 게임 시작 시 이전 실행 로그를 덮어쓰므로 문제가 생기면 다시 실행하기 전에 `GAME/wick/wick-launch.log`를 확인하세요. 수신기만 설치한 뒤 무선으로 게임을 전송하면 별도 메뉴와 SDK 사본은 설치되지 않습니다.

## 게임 업데이트하기

카누에서 Link의 대기 화면을 열고 PC에서 실행합니다.

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make deploy
```

| 명령 | 동작 |
|---|---|
| `make deploy` | 빌드 후 변경 파일 전송 및 실행 요청 |
| `make deploy-only` | 빌드 후 변경 파일 전송, 대기 화면 유지 |
| `make redeploy` | 기존 ZIP으로 변경 파일 전송 및 실행 요청 |
| `make deploy CAANOO_IP=192.168.200.201` | 표시된 주소가 바뀐 경우 이번 전송 주소 지정 |

Link에서 시작한 게임은 L + R + 6번 버튼으로 종료하면 Link가 새 프로세스로 시작됩니다. 기본 메뉴에서 직접 실행했다면 카누 메뉴로 돌아갑니다. B로 Link를 종료합니다. 게임 실행 중에는 업데이트를 처리하지 않습니다. 연결이 안 되면 대기 화면의 IP, 같은 네트워크인지, 공유기 무선 단말 간 통신 차단 여부를 확인하세요.

기존 Wick Tide 전송 모드에서는 사전에 정한 11개 파일만 갱신합니다. 세이브와 설정은 전송 대상에서 제외됩니다. 업데이트 중 카드를 빼거나 전원을 끄지 마세요. 전송이 끊기면 대기 화면에서 같은 명령을 재시도하세요. 설치 도중 중단된 경우 다음 Link 시작 시 이전 파일 복구를 시도합니다.

## 개발 검증

Studio에서 `make test-link`는 qemu-arm과 테스트 키로 로컬 전송을 검증합니다. 위의 WICK_ZIP을 지정하면 실제 게임의 ARM926 시작 검사도 수행합니다. WSL의 `make test-link-windows`는 Windows 임시 폴더에서 설치 파일을 해시로 대조합니다. 실기에서는 Wi-Fi 유지, 버튼 매핑, 게임 실행과 복귀를 별도로 확인하세요.

## 실기 시작 오류 기록 (2026-12-20)

Wick Tide가 타이틀 전에 종료되며 Link에 `Wick exit 139`가 표시됐다. OpenGL ES 의존성을 뺀 빌드에서도 재현됐다. 진단 빌드에서 마지막 외부 호출은 `port(1,12,...)`였고, 이후 VM의 메모리 읽기에서 오류가 발생했다. 아래 주소는 당시 진단 빌드에만 해당한다.

| 항목 | 값 |
|---|---|
| 마지막 호출 | STAGE 51, FIELD 12, IP 389 |
| 오류 위치 | PC 0002BCCC, dvm.c의 movi 메모리 → 레지스터 경로 |
| 오류 주소 | ADR 416A8008, R0 00340000 |
| 실기 확인 | 수정 후 타이틀 표시 및 버튼 조작 성공 |

VM 피연산자의 주소는 바이트 단위다. GPH GCC 4.2.4는 정렬을 1로 선언한 스칼라 타입에도 ARM 워드 접근을 생성했다. 예컨대 전역 변수 `screen`의 오프셋 52는 `0x34`인데, 실기의 `0x00340000`은 16비트 회전된 값과 일치했다. `vendor/dumlet/dvm/dvm.c`에서 정수와 실수 접근에 packed 필드를 사용하도록 수정했다. VM 프로그램 형식과 저장 파일 형식은 그대로다.

SDK가 준비된 Studio 소스 트리에서 `make test-arm-vm-alignment`를 실행하면 일반 VM과 내장 VM의 -Os 및 -O2 빌드에서 바이트 읽기와 쓰기를 검사한다. QEMU의 시작 테스트만으로는 이 문제를 발견하지 못했다. 이후 실기에서 문제가 생기면 해당 실행 파일과 **동일한 빌드**의 심볼을 보존하고 `wick-launch.log`를 다음 실행 전에 확인한다.

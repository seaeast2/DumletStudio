# Wick Tide를 카누에 Wi-Fi로 전송하기

Dumlet Link는 카누의 GAME 메뉴에서 실행하는 Wick Tide 전용 수신기입니다. PC와 카누를 같은 신뢰할 수 있는 Wi-Fi에 연결하세요. 수신 화면에 표시된 IPv4 주소로 PC가 TCP 38270에 연결합니다. 공유기 포트 개방은 필요 없습니다.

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

Link는 사전에 정한 11개 파일만 갱신합니다. 세이브와 설정은 전송 대상에서 제외됩니다. 업데이트 중 카드를 빼거나 전원을 끄지 마세요. 전송이 끊기면 대기 화면에서 같은 명령을 재시도하세요. 설치 도중 중단된 경우 다음 Link 시작 시 이전 파일 복구를 시도합니다.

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

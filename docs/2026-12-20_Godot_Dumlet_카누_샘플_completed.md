# Godot · Dumlet · GPH SDK 통합 실험

2026-12-20 개발 환경과 샘플 실행 검증 완료. [실행 안내](cloudpost/2026-12-20_Cloudpost_실행_안내_completed.md) · `dist/cloudpost.zip`은 로컬 빌드로 생성

카누 실기 구동은 미검증이다. 기존 Screen 색 띠 실험과 분리해 진행한다. Docker와 QEMU는 사용하지 않는다.

## 목표와 검증 순서

- [x] Dumlet 원본 버전과 의존성을 확인하고 Linux에서 .dum → .vm 컴파일 및 DVM 실행을 검증한다.
- [x] Godot 4 프로젝트에 편집 가능한 2D와 3D 장면을 만들고 배치 정보를 내보낸다.
- [x] PC에서 Dumlet 게임 로직이 각 장면을 움직이는지 320×240 프레임으로 검증한다.
- [x] GPH SDK로 ARM용 실행 파일을 만들고 ELF와 배포 파일을 확인한다.
- [x] Godot 실행과 PC 미리보기, 카누 실기 결과를 구별해 기록한다. 두 샘플의 실행 확인 후 완료 처리한다.

## 실행 기록

아래는 시간순 기록이며 초기 실행 제약의 해결 결과는 마지막 항목에 있다.

### 2026-12-20 · 환경 조사

일반 WSL에서 기존 PC32와 GPH 색 띠 빌드가 성공했다. 이 세션에서는 i386 실행이 SIGSYS로 중단되며 기본 Python도 i386이다. Godot 실행 파일은 PATH에 없다. 먼저 네이티브 Linux 검증 경로를 구성한다.

### 2026-12-20 · Linux 이식 1차 검증

- [x] Dumlet bbff041b8be1b636464656e99f79aaf24b020923의 컴파일러와 VM에 필요한 소스, RapidJSON v1.1.0 헤더를 vendor에 보관했다.
- [x] Linux x86_64에서 dumletc --verify-ir로 원본 test/arr_01.dum을 컴파일하고 DVM에서 실행해 100을 확인했다.
- VM은 단일 스레드에서 사용한다. 플랫폼별 DLL 대신 호스트와 직접 링크한다. Windows 디버거와 드라이버는 이번 포팅에 포함하지 않는다.

### 2026-12-20 · Cloudpost 샘플과 네이티브 플레이어

- [x] dawn.tscn에 2D 다각형 120개, flight.tscn에 3D 박스 25개를 배치했다. 최초 .level은 장면과 같은 좌표 데이터로 생성했다. Godot 자체에서 재수출한 결과는 아직 검증 전이다.
- [x] Dumlet frame(int,int,int) 콜백을 FFI 55번에 등록했다. PC 입력 및 종료를 DVM에 돌려준다.
- [x] Linux x86_64에서 각 .vm으로 320×240 RGB565 화면을 생성했다. 1·29프레임이 다르고 열기구와 복엽기 이미지가 표시됨을 확인했다.
- [x] C 런타임의 32비트 SDL 링크 성공. 이 세션에서는 i386 실행 불가.
- [x] DVM의 시프트 범위와 비정렬 정수 및 실수 접근을 수정했다. 두 샘플 각각 180프레임 ASan·UBSan 통과. 이 환경의 ptrace 제약으로 누수 검사는 제외했다.
- [x] Godot 4에서 씬 로드 및 재수출과 미리보기 검증. 아래 최종 실행 기록 참고.
- [x] ARM용 컴파일과 ELF 검사. 이후 환경에서 성공했다. 초기 GPH sysroot 헤더 구문 검사는 통과했고 GPH GCC 자체는 이 세션에서 SIGSYS로 중단됐다.
- [x] PC32 창과 조작 확인. 카누 SD 카드 실행 및 조작 결과는 실기가 준비되면 별도로 기록한다.

최초 검증에서는 하드웨어 GLES 초기화 의존성을 줄이기 위해 소프트웨어 렌더러를 선택했다. 3D 장면은 원근 투영, 삼각형, 면 조명, 깊이 버퍼를 사용한다. 장기 렌더러는 미정이다.

### 2026-12-20 · 실행 절차와 회귀 검사

- [x] UTF-8 문자열과 정수·실수 변환 출력 `카누 15 1.25` 확인.
- [x] Godot F5용 무입력 재생 데이터 640프레임과 360프레임 생성. 두 장면의 네이티브 APNG 캡처를 저장했다.
- [x] [실행 안내와 캡처](cloudpost/2026-12-20_Cloudpost_실행_안내_completed.md), [일반 WSL 검증 스크립트](../scripts/wsl-test.sh) 추가. Godot 4 실행과 GPH 빌드 성공 여부는 build/cloud/wsl.log에서 확인한다.

### 2026-12-20 · 깨끗한 작업 폴더 재현

- [x] 기존 빌드 디렉터리와 vendor/dumlet/out을 제외하고 복사해 전체 컴파일, check, PC32 링크, sanitize를 다시 통과했다. 두 29번째 프레임이 이전 빌드와 바이트 단위로 일치했다.
- [x] Dawn 160프레임, Flight 120프레임 APNG의 프레임 개수와 압축 해제 크기, 청크 CRC를 검사했다.
- 초기 제약 기록. 다음 검증은 일반 WSL에서 `bash scripts/wsl-test.sh`로 진행한다. 이 세션에서는 github.com DNS 조회 실패와 SDK 실행 SIGSYS가 재현됐다. 외부 실행 결과가 도착할 때까지 Godot 수출 및 ARM 성공을 기록하지 않는다.

### 2026-12-20 · Godot, PC32 및 ARM 최종 결과

- [x] 실행 환경 변경 후 i386 시험을 통과했다. Godot 4.4.1 공식 ZIP의 SHA-512를 확인하고 설치했다. 에디터를 직접 열어 프로젝트를 불러왔다.
- [x] Godot으로 2D 다각형 120개와 3D BoxMesh 25개를 수출했다. 두 .level 모두 최초 좌표로 만든 데이터와 바이트 단위로 일치했다.
- [x] Godot 4.4.1 렌더링 창에서 두 장면 모두 320×240 뷰포트의 프레임이 변화했다. 실제 실행 창에서 Tab 장면 전환, Esc 정상 종료를 확인했다. Mesa llvmpipe 환경에서 수직 동기화 설정 경고가 있었으며 기본 무음 드라이버로 시험했다.
- [x] PC32의 x87 중간 정밀도로 Flight의 두 픽셀이 달랐다. PC32에서 SSE2를 사용한 후 두 샘플의 29번째 프레임이 각각 x86_64와 완전히 일치했다. SDL 창 320×240에서 오른쪽 이동과 회전 및 Esc 종료를 확인했다.
- [x] GPH GCC 4.2.4에서 거부된 darray 중복 typedef를 제거했다. 각 .gpe는 76,379바이트, ARM ELF32 little endian EABI4이며 로더는 /lib/ld-linux.so.3이다. SDL 1.2, libm, libgcc_s 및 libc에 의존한다. 두 폴더는 실행 코드를 공유하고 .vm과 .level이 다르다.
- [x] ./cloudpost.sh all 및 ./cloudpost.sh frames 성공. ZIP의 각 .gpe와 .vm 및 .level을 원본과 대조하고 6개 항목의 CRC를 검사했다. 실행별 기록은 build/cloud 아래의 all.log, render.log, dawn-arm.txt, flight-arm.txt에 남겼다.
- 실기 결과는 미확인이다. PC 실행과 ARM ELF 검증만으로 카누에서의 실제 표시, 조이스틱, 프레임 속도를 판단할 수 없다.

### 2026-12-20 · Moonwake 추가 실행

- [x] 범선과 등대가 있는 [Moonwake](cloudpost/moonwake.png)를 추가했다. Godot 4.4.1에서 다각형 364개를 내보내고 320×240 애니메이션을 확인했다.
- [x] Dumlet PC32 창에서 방향키와 Esc를 시험했다. 세 장면의 PC32와 x86_64 29번째 프레임이 각각 일치했다.
- [x] 세 샘플이 포함된 SD 카드용 ZIP 9개 항목을 검사했다. 카누 실기는 미확인이다.

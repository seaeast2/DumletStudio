# Godot과 Dumlet으로 3D 게임 만들기

Linux x86_64용 제작 도구다. Godot 4.4.1에서 위치와 속성을 편집하고, Dumlet이 매 틱 행동을 결정한다. 실행할 때는 PC32와 ARM용 Studio 플레이어가 같은 바이트코드를 읽는다. GDScript는 편집과 내보내기에만 사용한다.

## 소스 트리에서 시작

Studio 루트에서 최초 한 번 `make studio-players`를 실행한다. 이 단계에서만 네이티브 빌드 환경과 GPH SDK를 쓴다. 이미 플레이어와 도구가 준비됐다면 아래부터 시작한다. 새 프로젝트 경로는 아직 없는 폴더를 선택한다.

```bash
export STUDIO="$HOME/works/caanoo"
cd "$STUDIO"
make new-3d PROJECT="$HOME/works/caanoo-projects/beacon"
cd "$HOME/works/caanoo-projects/beacon"
make run
make editor
```

**Beacon**은 금색 표식 옆에서 청록색 수정을 움직이는 작은 예제다. 방향키나 스틱으로 움직이고 X나 B로 닫는다. Godot에서 `levels/stage_001.tscn`의 Beacon을 옮겨 저장한다. `main.dum`의 `speed=3`을 5로 바꾸면 이동 속도가 달라진다. **Project → Tools → Dumlet 3D**에서 **Validate Levels**, **Play on PC**, **Build Caanoo ZIP**을 차례로 눌러 본다. 게임 실행과 배포에는 이 메뉴를 사용한다. F5는 Godot 장면 자체를 연다.

| 작업 | 게임 폴더의 명령 |
|---|---|
| PC 미리보기와 Godot 검사 | `make pc editor-check` |
| 독립 장면을 바로 실행 | `make level-run STAGE=1` |
| 충돌체 또는 빛 확인 | `make level-debug STAGE=1`, `make light-preview STAGE=1` |
| SD 카드용 ZIP | `make package` 후 dist 안의 ZIP에서 game 폴더를 SD 루트에 병합 |
| Wick Tide의 기존 Link 수신기로 전송 | `make deploy CAANOO_IP=192.168.200.200` |

Link의 파일 목록은 현재 Wick Tide 전용이다. Beacon은 SD 카드의 `game/beacon/beacon.gpe`로 실행한다. 두 게임을 함께 둘 수 있다. 저장과 설정은 ZIP에 들어가지 않는다.

## C 컴파일러 없는 PC

이미 준비된 Studio에서 `make studio-content-kit`을 실행한다. 이 명령은 별도 임시 디렉터리에서 새 프로젝트와 Godot 패키징을 검사한 뒤 `build/studio3d-kit.zip`을 만든다. 키, SDK, 게임 원본과 네이티브 소스는 포함하지 않는다. 기본 2D 설치판과 별도로 사용한다.

대상 PC에는 Bash, Make, Python 3.10 이상, Godot 4.4.1, PC32용 SDL 1.2·EGL·GLES 1.x 런타임과 i386 로더가 필요하다. ES 드라이버가 없으면 장면 미리보기는 CPU로 실행할 수 있다. Link는 libsodium23을 쓴다. 실행 권한을 보존하는 unzip을 사용한다.

```bash
unzip studio3d-kit.zip -d "$HOME/tools"
export STUDIO="$HOME/tools/studio3d"
export GODOT=/absolute/path/to/Godot_v4.4.1-stable_linux.x86_64
python3 "$STUDIO/scripts/studio3d.py" new "$HOME/Beacon"
cd "$HOME/Beacon"
make editor
make package
```

다른 셸에서 작업할 때도 STUDIO와 GODOT을 지정한다. 기존 프로젝트에서는 프로젝트 루트에서 바로 `make pc` 또는 `make package`를 실행한다. 배포판을 갱신할 때에는 플레이어, Dumlet 컴파일러, 편집기 확장과 API를 같은 버전으로 교체한다.

## 어디를 수정할까

- `project.json`은 버전 1의 자산 목록이다. id와 Makefile의 GAME을 맞추고 title, entry, save, prefs, bank를 지정한다. start는 첫 장면 ID이며 required는 1부터 연속으로 필요한 ID 수다. models는 Q7 메시 뱅크의 모델 수다. 모델 변경 시 project.godot의 dumlet/lighting/bank와 editor/models도 맞춘다. layout과 rig는 선택 항목이다.
- `levels/*.tscn`에는 1~32767의 고유 ID와 Player, Boss, 주 Exit를 하나씩 둔다. 보조 출구는 하나까지 가능하다. 목적지 0은 스크립트가 다음 장면을 결정한다. 현재 장면 규격에서 Boss는 필수지만 스크립트가 스폰을 결정한다. Beacon은 해당 마커를 사용하지 않는다. 전체 256장면, 장면당 32마커, 총 2,048마커까지 허용한다.
- `scripts/*.dum`과 entry는 함께 컴파일한다. 노드 클래스는 `actors/`에 두고 Godot의 NPC에 연결한다. 외부 함수 선언은 Studio의 `runtime/iso/studio/studio.dum`에서 자동으로 가져온다. 런타임에 GD 스크립트를 호출하지 않는다.
- `assets/`의 메시, 영문 글리프, 선택적인 번역·한글 글리프·악보는 콘텐츠다. SD의 `assets/glyphs.bin`은 DST1 목록과 폰트, 번역, 악보를 합친 결과물이다. 소스 폴더의 글리프와 구분한다.
- 새 장면은 **New Level** 또는 **Duplicate Current Level**로 만든다. 출구 연결과 실제 전환 조건은 게임 스크립트가 정한다. 자동 내보내기는 이전 정상 ZIP을 유지하면서 누락된 목적지, 모델 범위, 잘못된 노드 참조 등 정적으로 확인할 수 있는 오류를 차단한다. 실행 중 계산되는 ID는 스크립트에서 `sceneExists` 등으로 검사한다.

## 한 틱의 흐름

1. `previewScene()`이 0이면 `projectSetting(0)`을 사용한다. `sceneOpen(id,x,z)`은 노드와 물리 상태를 준비한다. 1 Godot 단위는 월드 16단위, XZ 평면은 2560×1536, 회전은 한 바퀴 16단계다. `markerValue(0,-1,0)`은 개수, 마커 필드 0은 종류, 1·2는 장면 중심에 대한 X·Z 값이다.
2. `wantsFrame(id)`가 참이면 `beginView`와 `endView` 사이에서 그린다. 마지막 인수 1은 원근 투영, 0은 메뉴용이다. `worldOp`의 4는 접촉 그림자, 2는 모델 그리기 시작, 3은 장면 소품을 그린다. `groupItem`으로 장면당 고정 소품 32개를 등록하고 `drawGroup`의 비트로 숨길 수 있다. `modelOp`은 모델 ID와 X·Y·Z, 크기 1~256, 회전을 받는다. 색은 UI에 RGB565, 지면에 RGB888을 쓴다.
3. `inputFrame()`은 화면을 표시하고 50ms 틱에 맞춰 입력을 받는다. 음수면 종료한다. 좌·우·상·하는 1·2·4·8, A·B·X·Y는 16·32·64·128이다. 그리기를 생략해도 입력과 시뮬레이션은 계속한다.
4. `contactBegin()` 뒤에 `slide`로 이동하고 `syncBodies()`로 반영한다. 음수 슬롯은 플레이어, 0~7은 다른 몸체다. `contactEnd(action)`은 진입 트리거 비트와 노드 접촉을 처리한다. `emitShot`은 최대 48개, 속도는 1/4 월드 단위다. `stepShots()`가 한꺼번에 이동과 충돌을 처리한다. 피해량과 보상은 게임이 정한다.
5. 저장 구조는 Dumlet에서 정의한다. `readWords(0)`과 `readWords(1)`은 본파일과 백업을 읽는다. `saveGet`, `saveSet`은 인덱스 0~255를 쓴다. `writeWords(count,rotate)`는 임시 파일을 쓴 후 교체하며 유효한 본파일만 백업으로 돌리도록 호출자가 rotate를 정한다.

## 회귀 검사

Studio의 `make test-studio-player`는 임시 프로젝트에서 네이티브 컴파일러 호출을 차단하고 Godot 메뉴 신호로 ZIP을 생성한다. 소품 이동, 규칙 변경, 잘못된 모델, 빌드 재현성도 확인한다. Wick Tide에서 `make test test-saves test-layers test-visibility test-content`를 실행한다. `make test-arm`은 추가로 qemu-arm과 GPH sysroot를 사용한다. 실기에서는 타이틀 Y로 렌더링과 전체 틱을 따로 측정한다.

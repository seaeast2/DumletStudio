# Godot 노드에 Dumlet 스크립트 직접 연결

2026-12-20 · **Linux 구현 및 검사 완료** · Godot 4.4.1 / Linux x86_64 및 WSL2

## 목표와 사용 흐름

Godot의 기존 GDScript 기능을 유지한다. 게임 개발자는 장면마다 연동용 `.gd`를 작성할 필요 없이 노드에 `.dum`을 연결하고 실행할 수 있어야 한다.

1. `Node2D`를 선택하고 **스크립트 연결(Attach Script)** 창에서 **Dumlet**을 선택한다.
2. 새 `res://scripts/mover.dum`을 만들거나 기존 파일을 Inspector의 **Script** 속성에 지정한다.
3. 스크립트 편집기에서 이동 코드를 수정하고 저장한다. F6으로 현재 장면을 실행해 움직임을 확인한다.
4. 에디터를 닫았다가 다시 열어도 연결이 유지된다. 같은 장면의 다른 노드는 GDScript를 계속 사용할 수 있다.
5. 같은 파일을 다른 노드에도 연결하면 각 노드의 위치와 상태가 독립적으로 변한다.

**첫 번째 이정표**는 한 노드에 기존 `.dum`을 직접 연결해 저장하고 다시 여는 것이다. 사용자 정의 파일 경로 속성, 별도 실행 노드, 장면별 GDScript 중계만으로는 이 기준을 충족하지 않는다.

## 구현 전 상태와 해결할 문제

| 현재 확인한 내용 | 설계에 미치는 영향 |
|---|---|
| [Starcatch 장면](../godot/starcatch.tscn)은 `starcatch.gd`를 연결하고 외부 플레이어의 `--pipe`로 입력과 위치를 주고받는다. | 전환할 때 루트의 기존 스크립트를 교체하고 장면 전환과 종료 입력도 보존한다. |
| [나머지 세 장면](../godot/showcase.gd)은 미리 계산한 `.track`을 재생한다. | 기존 미리보기를 유지하고 새 방식의 동작은 별도 시험 장면에서 검증한다. |
| 기존 `samples/starcatch.dum`는 Godot 프로젝트의 `res://` 밖에 있고 [패키징 스크립트](../scripts/package.sh)는 파일명을 기준으로 컴파일한다. | 전환한 소스는 `godot/scripts/`에 한 벌만 둔다. 빌드는 장면에 연결된 파일을 기준으로 한다. |
| [플레이어](../runtime/player.c)는 전역 VM과 FFI를 초기화하고 `dvm_run()`을 호출한다. Dumlet의 `main()`이 반복문을 소유한다. | Godot 메인 스레드에서 기존 반복문을 실행하면 화면이 멈출 수 있다. 호출 단위, 상태 분리, 중단 방법을 검증한다. |

기준 버전은 [Dumlet 서브모듈 통합 기록](2026-12-20_Dumlet_Linux_서브모듈_completed.md)의 `1da005c`다. Linux DVM은 단일 스레드를 전제로 한다.

## 구현 방향

우선 Godot 4.4.1 공식 바이너리와 C++ GDExtension 조합을 시험한다. 아래 이름과 경로는 제안이며 실제 구현 가능성은 1단계에서 판정한다.

| 구성 요소 | 책임 |
|---|---|
| `extensions/dumlet/` | C++ 확장 소스와 빌드 설정. Godot 4.4 호환 `godot-cpp` 버전을 고정한다. |
| `godot/addons/dumlet/` | `.gdextension` 등록 파일과 에디터용 템플릿. 빌드한 공유 라이브러리는 Git에서 제외한다. |
| `DumletLanguage` | `ScriptLanguageExtension`을 통해 언어 이름, 확장자, 생성 템플릿과 진단 기능을 제공한다. |
| `DumletScript` | `ScriptExtension`으로 소스와 대상 노드 타입을 표현한다. 전용 로더와 세이버가 UTF-8 `.dum`을 읽고 저장한다. |
| `DumletScriptInstance` | 노드별 실행 상태와 객체 수명을 관리하고 Godot의 호출을 Dumlet에 전달한다. |
| Dumlet 컴파일러와 DVM | 호스트에서 소스를 컴파일하고 게임 로직을 실행한다. Caanoo에는 바이트코드와 기존 C 런타임을 배포한다. |

편집 중에는 스크립트의 소스와 타입만 읽는다. Inspector 표시, 장면 열기, 내보내기 과정에서 게임 코드가 실행되지 않도록 편집용 인스턴스와 실행용 인스턴스를 구분한다.

## 단계별 작업과 통과 기준

### 1. 기존 파일 연결과 저장 검증

- [x] `make godot-extension` 빌드 경로를 마련한다. 새 복제본에서 확장 빌드, 최초 스캔, 에디터 시작과 종료를 재현한다.
- [x] 언어, `.dum` 리소스 로더와 세이버를 등록하고 종료 시 해제한다. GDScript도 계속 목록에 표시되는지 확인한다.
- [x] 최소 `DumletScript`를 만들고 `Node2D`의 기본 Script 속성에 기존 파일을 연결한다. 실제 실행 인스턴스의 생성·해제와 시험 호출 전달도 확인한다.
- [x] 장면 저장 후 `.tscn`의 외부 스크립트 경로와 노드의 `script` 참조를 검사한다. 에디터 재시작 후 `get_script().resource_path`가 원래 `res://…dum`과 일치하는지 확인한다.

**판정** — UI 연결, 저장·복원, 실행 인스턴스 호출이 모두 성공하면 다음 단계로 진행한다. C++ 바인딩에서 누락된 기능은 4.4.1의 C 인터페이스로 먼저 시험한다. 공식 바이너리에서 막히면 최소 재현 장면과 실패 지점을 기록하고 엔진 모듈 방식의 유지 비용을 검토한 뒤 방향을 결정한다.

### 2. 스크립트 생성, 편집, 컴파일

- [x] Attach Script에서 Dumlet을 선택해 유효한 기본 템플릿을 생성한다. 내장 스크립트는 후속 범위로 두고 외부 파일부터 지원한다.
- [x] 내장 편집기에서 열기, UTF-8 저장, 외부 변경 다시 읽기와 연결 해제를 검증한다. 지원하지 않는 노드 타입에는 이유를 표시한다.
- [x] 에디터에서 저장 후 F6을 누르면 최신 소스를 `dumletc --verify-ir`로 컴파일한다. 컴파일러 경로와 빌드 준비를 Studio 실행 스크립트에 연결한다.
- [x] 소스, import 의존성, 컴파일러 또는 생성 코드가 바뀌면 캐시를 무효화한다. 컴파일 오류 시 원본 파일과 행을 표시하고 이전 바이트코드 실행을 막는다.

**통과 기준** — 정상 코드 수정, 의도적인 문법 오류, 오류 수정 후 재실행까지 에디터 재시작 없이 확인한다.

### 3. 게임 실행과 노드별 상태

- [x] [DVM 공개 API](../vendor/dumlet/dvm/include/dvm.h)와 [기존 Dumlet 스크립트 예제](../vendor/dumlet/test/Engine/MyScript.dum)를 조사한다. 초기화, 한 번의 갱신, 종료를 각각 호출하고 반환할 수 있는 최소 실험을 만든다.
- [x] `_ready`, `_process(delta)`, `_exit_tree`에 대응하는 Dumlet 함수 규약을 확정한다. 기존 `main()` 기반 프로그램의 실행 방식은 보존한다.
- [x] 우선 장면당 VM 하나와 노드별 상태를 시험한다. 함수 호출·중단 API가 부족하면 Dumlet 저장소에서 보완하고 독립 테스트 후 Studio의 서브모듈 커밋을 갱신한다.
- [x] 첫 API는 자기 노드의 2D 위치 읽기·쓰기와 좌우 입력으로 제한한다. 같은 소스를 연결한 두 노드의 상태, 한 노드 삭제와 재생성, 장면 전환 후 참조 해제를 검사한다.
- [x] 무한 반복에 대한 실행 한도와 오류 반환을 검증한다. 잘못된 스크립트로 에디터가 멈추거나 종료되지 않아야 한다.

**통과 기준** — 별도의 연동용 `.gd` 없이 두 노드가 독립적으로 움직인다. 다른 노드의 GDScript도 동작하고 실행 중지 후 다시 시작하면 상태가 초기화된다.

### 4. Starcatch 전환과 Caanoo 빌드

- [x] [기존 자동 검사](../tests/starcatch.py)의 입력과 기대 결과를 기준으로 저장한다. Starcatch의 게임 반복문을 한 틱 단위로 분리하고 기존 30Hz 규칙을 유지한다.
- [x] 루트의 `starcatch.gd`를 `res://scripts/starcatch.dum`으로 교체한다. 위치 그룹, 좌우 이동, 점수, 라운드 초기화, Esc와 Tab을 검증한다.
- [x] [내보내기 도구](../godot/export.gd)에서 노드 경로와 연결된 Dumlet 소스를 추출한다. 장면별 진입 코드와 바인딩을 생성해 PC32와 ARM에서 기존 `game.vm` 로딩 방식을 유지한다.
- [x] 새 복제본에서 Godot 없이도 `./cloudpost.sh check`가 가능하도록 필요한 장면 데이터와 연결 정보를 저장한다. Godot 내보내기 검사에서 저장된 정보와 실제 장면의 차이를 감지한다.
- [x] Godot과 네이티브 플레이어에 동일한 입력을 주고 틱별 위치와 점수를 비교한다. PC32와 오프라인 플레이어는 기존 프레임 비교도 유지한다.

**통과 기준** — Starcatch가 하나의 Dumlet 원본으로 Godot과 PC32에서 실행된다. ARM 빌드와 SD 카드 ZIP 검사에 성공하고 기존 세 장면도 정상 동작한다. 카누 실기 실행 여부는 별도로 기록한다.

## 완료 검사와 후속 범위

| 검사 | 확인 방법 |
|---|---|
| 에디터 사용성 | 실제 UI에서 생성, 기존 파일 연결, 편집, 저장, 재시작, 해제, F6 실행을 순서대로 확인한다. |
| 자동 검사 추가 | `make test-dumlet-godot`을 만들어 headless 모드에서 리소스 복원, 콜백 순서, 상태 분리, 오류 복구를 검사한다. |
| 기존 기능 회귀 | `./cloudpost.sh check`, `./cloudpost.sh frames`, `./cloudpost.sh all`, `make sanitize`를 실행한다. |
| 재현성 | 서브모듈을 포함한 새 복제본에서 설치와 실행을 반복하고 README에 필요한 명령과 버전을 기록한다. |

첫 구현은 Linux에서 외부 `.dum` 파일과 `Node2D`에 집중한다. 다음 단계에서 `Node3D`, Inspector 변수 노출, 구문 강조, 자동 완성, 중단점 디버깅과 Windows용 확장을 순차 검토한다.

각 단계가 끝날 때 확인한 버전, 명령, 결과와 미해결 항목을 이 문서에 누적한다. 1~4단계와 완료 검사를 통과하면 파일 이름의 `_working.md`를 `_completed.md`로 변경한다.

## 근거 자료

- [Godot 4.4 GDExtension C++ 예제](https://docs.godotengine.org/en/4.4/tutorials/scripting/gdextension/gdextension_cpp_example.html)와 [언어 등록 API](https://docs.godotengine.org/en/4.4/classes/class_engine.html#class-engine-method-register-script-language)
- [ScriptLanguageExtension](https://docs.godotengine.org/en/4.4/classes/class_scriptlanguageextension.html), [ScriptExtension](https://docs.godotengine.org/en/4.4/classes/class_scriptextension.html), [4.4.1의 스크립트 인스턴스 C 인터페이스](https://github.com/godotengine/godot/blob/4.4.1-stable/core/extension/gdextension_interface.h#L2462-L2472)
- [ResourceFormatLoader](https://docs.godotengine.org/en/4.4/classes/class_resourceformatloader.html)와 [ResourceFormatSaver](https://docs.godotengine.org/en/4.4/classes/class_resourceformatsaver.html)

## 2026-12-20 구현 및 검증 기록

Linux x86_64, Godot 4.4.1.stable.official.49a5bc7b6, godot-cpp `godot-4.4.1-stable`, Dumlet `1da005c`에서 확인했다. WSL2와 카누 실기는 이번 검사에 포함하지 않았다.

### 1단계

- `make godot-extension`으로 [확장](../extensions/dumlet/extension.cpp)을 빌드한다. godot-cpp의 생성 바인딩과 C 인터페이스의 `script_instance_create3`를 함께 쓴다. 에디터는 placeholder를 사용하며 플레이어 시작은 실행 중인 노드의 ready 시점까지 미룬다.
- [시험 장면](../godot/movers.tscn)의 Polygon2D 두 개가 같은 외부 리소스를 사용한다. `make test-dumlet-godot`에서 연결을 해제하고 다시 지정한 뒤 저장한 외부 경로와 참조, 별도 프로세스에서 복원한 경로를 검사했다.

### 2단계

- 임시 프로젝트의 EditorPlugin으로 실제 ScriptCreateDialog에서 GDScript와 Dumlet 항목을 확인하고 Dumlet을 선택했다. 템플릿 생성, Script 속성 연결, 내장 편집기에서 한글 주석 저장, 편집기 재시작 후 경로와 내용 복원, 연결 해제와 기존 파일 재지정을 확인했다.
- F6에 해당하는 `EditorInterface.play_current_scene()`을 사용했다. 자동화 타이머의 콜백 안에서 바로 실행했을 때 편집기가 한 번 종료됐다. 호출을 다음 유휴 시점으로 미룬 뒤 정상 실행됐고 같은 세션에서 문법 오류의 파일과 행을 확인한 후 수정하고 재실행했다. 물리 키보드 입력과 Inspector 드래그는 자동화하지 않았다.
- [컴파일 스크립트](../scripts/compile-node.sh)는 매번 원본, import 검색 경로, 공통 선언과 진입 코드를 컴파일러에 전달한다. 실행용 파일을 재사용하지 않는다. 진단은 실행 시 출력 창에서 확인한다.

### 3단계

- 공개 API에는 실행 중인 VM의 임의 함수를 호출하고 시간 한도를 강제하는 조합이 없어 프로세스 단위로 분리했다. 서브모듈 변경 없이 [진입 코드](../extensions/dumlet/main.dum)가 ready, process, exit_tree를 호출한다. 노드 수에 비례해 컴파일 비용과 프로세스 메모리가 증가한다.
- [자동 검사](../godot/test_dumlet.gd)에서 같은 장면의 GDScript 실행, 독립 이동, 삭제와 재생성, 외부 소스 reload, 오류 복구, 정상 종료 로그, 무한 반복 중단을 확인했다. 컴파일은 10초, 소켓 응답은 500ms, 종료 대기는 250ms로 제한한다.

### 4단계

- [Starcatch](../godot/scripts/starcatch.dum)는 루트에서 30Hz로 갱신한다. 지연된 프레임당 최대 다섯 틱을 처리한다. [기존 입력 검사](../tests/starcatch.py)를 유지하고 Godot과 오프라인 플레이어에 같은 입력을 주어 650틱 동안 점수 표시를 포함한 그룹 위치를 비교했다. Tab과 Esc에 대응하는 입력 액션도 검사했다.
- [연결 목록](../samples/starcatch.nodes)은 루트 경로와 소스를 기록한다. export가 실제 연결과 비교하고 패키징은 이 목록에 따라 공통 진입 코드와 원본을 하나의 game.vm으로 컴파일한다. 네이티브 지원 범위는 장면당 루트 스크립트 한 개다.
- `./cloudpost.sh check`, `./cloudpost.sh frames`, `./cloudpost.sh all`, `make sanitize`, `make test-dumlet-godot` 통과. 네 장면의 애니메이션, PC32와 오프라인 프레임 일치, ARM 형식 및 SD ZIP 12개 파일을 확인했다.
- 로컬 저장소와 지정 버전의 Dumlet을 별도로 새로 복제하고 작업 트리 변경을 반영한 뒤 기존 빌드 캐시 없이 check와 test-dumlet-godot을 반복했다. Godot은 설치된 공식 바이너리를 GODOT 환경 변수로 지정했다.

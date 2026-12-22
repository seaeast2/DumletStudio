# 07 · Godot 노드와 Dumlet 클래스

![전사 솔이 두 봉인을 풀어 호박 열쇠와 푸른 열쇠를 얻는 장면](oaths.gif)

등불의 바다의 80번 전장 **두 경비병의 맹세**다. 항구를 막은 두 경비병이 각자 맹세를 풀어 줄 사람을 기다린다. 가까이 가면 각자의 대사가 나온다. 솔이 첫 번째 봉인을 두 번 치면 호박 열쇠를 얻고 첫 문이 열린다. 다른 봉인은 세 번을 쳐야 풀린다. 순서는 자유다. 열쇠는 얻는 즉시 해당 문에 사용한다.

## 바로 플레이하기

Dumlet Studio 소스 트리와 Wick Tide 프로젝트에서 실행한다. PC32, Godot 4.4.1과 GCC가 필요하다. 카누용 ZIP을 만들 때는 GPH SDK도 필요하다.

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make level-run STAGE=80
```

방향키로 움직이고 경비병 옆에서 **Z**를 누르고 있으면 된다. 카누에서는 스틱과 **A**를 사용한다. 열쇠 두 개를 얻고 몬스터와 보스를 처치한 뒤 북쪽 출구로 가면 76번 등불 부두에 도착한다. 일반 캠페인에서는 2번 구역을 클리어한 뒤 시작 위치 서쪽의 청록색 원에서 A를 눌러 들어간다.

직접 실행한 미리보기는 `build/preview.sav`에 저장한다. 체크포인트는 구역 입장 시점이다. 이어하기로 이 구역을 다시 열면 경비병 HP와 문은 입장 상태에서 시작한다.

## Godot에서 조절하기

```bash
make editor
```

1. `levels/stage_080.tscn`을 연다. 장면 트리에서 **Azure**를 선택하고 Inspector의 **Actor**를 펼친다. 자식 **Mind**의 Script 슬롯을 보면 `actors/watch.dum`이 연결되어 있다. Amber의 Mind도 같은 파일을 사용한다.
2. Azure의 **Hp**를 3에서 5로 바꾼다. **Door**는 AzureGate로 유지한다. Inspector의 되돌리기 화살표를 누르면 클래스 기본값 2로 돌아간다. Amber의 HP에는 영향이 없다.
3. 저장하고 **Project → Tools → Dumlet 3D → Play Current Level**로 실행한다. 기본 F5는 Godot 장면을 열며, 네이티브 게임은 이 메뉴로 실행한다.
4. **Build Caanoo ZIP** 또는 `make package`를 실행한다. `dist/wick-tide.zip`을 풀고 game 폴더를 SD 카드 루트에 복사한다. `game/wick/wick.gpe`를 실행한다. 개인 세이브와 편집용 스크립트는 ZIP에 포함하지 않는다.

![Godot에서 Azure를 선택한 화면. Actor에 HP, 대화, 활성 여부, 높이, 문 참조가 표시된다](oaths-inspector.png)

| Inspector | 저장 형식 | 이 장면에서 하는 일 |
|---|---|---|
| Hp | 정수 | 봉인에 필요한 타격 횟수 |
| Dialogue | 열거 | 호박색 또는 푸른색 강조와 획득 문구 선택. 접근 대사는 NPC의 Message에서 편집 |
| Awake | 불리언 | 접촉과 타격에 반응할지 결정. 꺼 두면 이 경비병이 담당하는 문을 열 수 없다 |
| Lift | 고정소수점 | 충격 파티클 높이. 1.5는 런타임에서 24가 된다 |
| Door | 문 노드 참조 | 씬 안에서 고유한 Actor ID로 문을 찾는다 |

## 새 인스턴스 만들기

가장 간단한 방법은 NPC 마커 전체를 복제하고 위치와 **Door**를 바꾸는 것이다. 복제한 NPC의 Actor ID가 고유한지 확인한다. 새 문은 Box 마커로 만들고 Gate 번호 1~15와 Actor ID 1~32767을 지정한다. Gate 번호는 물리 엔진의 열림 비트이며, Actor ID는 참조용이다. 서로 다른 문에는 각기 다른 번호를 쓴다. 같은 문을 여는 경비병이 여럿이면 누구든 먼저 봉인을 풀 수 있다.

직접 만들 때는 NPC에 고유한 Actor ID를 지정하고, 변환이 없는 Node3D 자식을 하나 추가한다. 자식의 Script 슬롯에 기존 `.dum`을 붙이거나 Dumlet 템플릿으로 만든다. 클래스의 공개 설정은 아래처럼 필드 옆에 표기한다. 실제 타격 처리와 문 열기는 `actors/watch.dum`을 참고한다.

```cpp
// @node3d Watch
class Watch {
    int hp;       // @field int 2
    int dialogue; // @field enum=Amber,Azure 0
    int awake;    // @field bool 1
    int lift;     // @field fixed 1.25
    int door;     // @field gate 0
    void ready() {}
    void fixed() {}
    void contact(int event) {}
    void exit_tree() {}
};
```

첫 줄의 클래스명과 실제 선언이 같아야 한다. 공개 필드는 한 줄에 하나씩 최대 16개다. 문 참조 기본값 0은 미지정 상태이므로 저장 전에 실제 문을 선택한다. 필드명이나 형식을 바꿀 때는 기존 오버라이드를 먼저 기본값으로 되돌린다. 잘못된 참조나 이전 형식이 남아 있으면 내보내기가 해당 장면과 마커를 알려 준다. 마커의 이름을 바꾸거나 순서를 옮겨도 ID는 유지한다.

## 실행 경로

- Godot은 장면 구성과 값 검증을 맡는다. `NODES := 1`을 지정한 프로젝트에서 `level_export.gd`가 설정을 내보낸다. `nodes.py`는 클래스별로 진입 코드를 만들고 dumletc의 타입과 메서드 정보를 확인한다. import를 포함한 입력과 생성 코드가 같으면 이전 결과를 쓴다.
- `levels.bin`과 `nodes.bin`을 한 쌍으로 배포한다. DNC1 표에는 장면·인스턴스 ID, 프로그램 번호, 초기값, 참조와 이벤트 비트가 들어간다. 카탈로그 해시와 파일 검사값이 맞지 않으면 로드를 중단한다. 신뢰한 컴파일러 출력만 사용한다.
- C 호스트가 같은 프로그램을 공유하는 각 인스턴스의 내장 VM을 직접 호출한다. 캠페인 VM과 클래스 실행기의 전역 상태는 링크 단계에서 분리했다. GDScript와 컴파일러는 편집·빌드 단계에서만 쓴다. 플레이 중에는 프로세스나 파이프를 만들지 않는다.
- 생성자를 실행하고 Inspector 값을 대입한 뒤 ready를 호출한다. 20Hz로 fixed를 실행한 뒤 근접 진입은 contact(1), 근접 기본 공격은 contact(2)로 전달한다. 다른 장면으로 갈 때 exit_tree를 호출하고 객체를 제거한다. 장면 세대가 지난 참조와 재진입을 거부한다. 한 번의 호출에 명령 20,000개와 스레드 CPU 시간 10ms 한도를 적용한다. 시간은 1,024명령 단위로 검사한다. 오류가 난 인스턴스는 중지한다.
- Wick Tide의 `watch.h`에서 actor_io의 연산 1은 HP와 강조색, 2는 열쇠와 물리 문, 3은 파티클, 4는 종료 집계, 5는 LOD, 6은 피격 클립, 7은 점광원을 제어한다. 다른 게임은 자체 C 호스트에 필요한 동작을 연결한다. 현재 내보내기 대상은 NPC의 3D 자식이며 참조 대상은 문이다. 한 전장은 기존 마커 32개 제한을 따른다.

## 검사하기

```bash
make test-nodes
make test-nodes-arm
make oaths-gallery  # GIF 인코딩에 Pillow 필요
```

ARM 재생 검사는 qemu-arm을 사용한다. 별도 경로라면 QEMU_ARM을 지정한다. 게임 프로젝트의 `docs/qa/nodes/`에 실제 측정 로그와 재현 방법이 있다.

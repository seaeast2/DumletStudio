# Godot 3D 레벨 편집 실습
![등불 부두와 Inspector](levels-editor.png)

![PC32 OpenGL ES 실행 화면](lantern-pier.png)

예제 프로젝트는 `~/works/caanoo-projects/caanoo-diablo`의 **등불의 바다**다. Studio와 게임 소스가 같은 PC에 있어야 한다. 아래 명령은 게임 폴더에서 실행한다.

```sh
cd ~/works/caanoo-projects/caanoo-diablo
make editor
```

## 첫 장면에서 새 전장까지

1. Godot 파일시스템에서 `levels/stage_076.tscn`을 열고 **3D** 탭을 선택한다. **Crew**를 고르고 F로 확대한다. Inspector에서 **Count**를 3에서 4로 바꾼다. 이동 도구 W로 X 또는 Z 방향으로 옮겨 저장한다.
2. **Project → Tools → Dumlet 3D → Play Current Level**을 누른다. 현재 장면을 저장한 뒤 PC 플레이어가 전사로 시작한다. 터미널에서 빌드 로그를 확인한다. 진행은 `build/preview.sav`에 기록된다. F5는 프로젝트 기본 Godot 장면을 연다.
3. **Duplicate Current Level**로 복제하거나 **New Level**로 시작한다. 마지막 ID 다음 번호로 파일을 만든다. 초기 데이터에서는 78번이다. 루트의 **Stage Title**을 바꾸고 **Use Quay**로 공통 부두 장식을 선택한다.
4. 같은 메뉴의 **Add Floor**, **Add Box**, **Add Enemy** 등으로 필요한 노드를 추가한다. 추가 직후 선택된 노드의 Inspector에는 현재 역할에 해당하는 값만 표시된다. 추가는 실행 취소가 가능하다. Ctrl+D로 같은 역할을 복제할 수도 있다.
5. 새 장면의 주 출구는 **Destination**을 0으로 둔다. 저장하고 `stage_001.tscn`에서 **LanternPier**의 **Destination**을 78로 바꿔 저장한다. 76번을 거쳐 가려면 1번은 그대로 두고 76번의 **Exit**을 78로 바꾼다.
6. **Validate Levels**로 저장된 장면 전체를 검사한다. **Play on PC**에서 새 항해를 시작하고 첫 보스 처치 후 시작 지점 오른쪽의 청록색 A GATE 원에서 Z 또는 A를 누른다. 테스트할 때는 1번의 **Play Current Level**을 쓰면 개인 진행 기록과 분리된다.
7. **Build Caanoo ZIP**을 누른다. 성공하면 `dist/wick-tide.zip` 안에 실행 파일, VM 프로그램, 레벨과 모델 데이터, 라이선스가 들어간다. 실패하면 기존 ZIP이 남을 수 있으니 터미널에서 결과를 확인한다.

## Inspector와 게임 규칙

| 역할 | 편집과 실행 |
|---|---|
| 루트 | Stage ID는 1~32767의 고유 정수다. Stage Title은 1~39자다. 노드는 루트 바로 아래에 놓는다. |
| Player | 한 개. 구역 중앙 기준 시작점이다. 본편의 기본 위치 (0, 4.375)에서는 다음 구역으로 걸어갈 때 기존 위치를 유지한다. |
| Floor | Area는 X와 Z의 전체 폭이다. 타일 중심이 들어가는 1×1 격자를 Paving, Earth, Water, Brick으로 칠한다. 겹치면 트리 아래쪽이 우선한다. 물의 이동 제한은 Box로 설정한다. |
| Box | 주인공·적·탄을 막는 빨간 사각형이다. Gate 0은 고정이고 1~15는 같은 번호의 Open gate 트리거에 연결된다. |
| Enemy | Enemy, Wave, Count, HP를 지정한다. 해당 무리의 기본 스폰을 대체한다. 한 무리 최대 8명, 1~3번째 무리 뒤에 보스가 등장한다. 3번째 무리를 지정하면 짧은 전장도 그 무리를 포함한다. HP 0은 기존 밸런스를 따른다. |
| Boss | 한 개. Boss, 첫 Pattern, HP를 지정한다. Auto는 원래 구역별 규칙이다. 이후 패턴과 단계 변화는 전투 AI가 처리한다. |
| NPC / Prop | Model 1~52, Height 1~128 월드 단위, Y축 회전 22.5도 단위다. NPC 반경 3단위 안에서는 Message가 자동 표시된다. 대사는 최대 50자다. |
| Trigger | 청록색은 Open gate, 금색은 Give XP다. Value는 문 번호 또는 경험치다. 입장당 각 한 번만 작동한다. 경험치는 구역당 합계 100까지다. 재시작은 입장 시점부터다. |
| Exit | 필수 출구 한 개와 선택 출구 한 개까지 지원한다. Automatic Position은 다음 본편 전장 좌표를 쓴다. 직접 옮기려면 끈다. Optional은 고정 위치와 양수 목적지가 필요하다. 보스와 구역 목표 완료 후 A로 선택한다. |

구역 중앙은 (0, 0, 0)이고 Godot 1단위는 게임 16단위다. X/Z 각각 ±14 안에 영역 전체를 넣는다. 바닥은 한 변 1 이상, 충돌과 트리거는 0.0625 이상을 권장한다. Y와 회전, 스케일은 기본값을 유지한다. 예외는 모델의 Y축 회전이다. 지형은 평면이며 공통 방파제와 장별 경관, 본편 목표는 게임이 생성한다. 편집기에서 색이 있는 도형은 배치 안내다. 최종 재질, 장애물과 통행 경로는 PC에서 확인한다. 숨긴 마커도 변환한다. 제외하려면 삭제한다.

본편 진행도와 장면 번호를 분리한다. 양수 목적지는 현재 본편 순번과 난이도를 유지한 채 다른 전장으로 연결한다. 0은 해당 순번의 보상·장 전환·엔딩 규칙으로 복귀한다. 예제의 연결은 1 → 76 → 2다. 추가 장면을 직접 미리 볼 때는 첫 구역 난이도를 적용한다. 본편 저장은 v4, 분기 저장은 장면 ID를 포함한 v5이며 v1~4도 읽는다. 배포 후 저장에 사용된 ID를 다른 장면에 재사용하지 않는다.

## 변환과 검증

- `make levels-check`로 정렬된 파일을 검사해 `build/levels.bin`을 교체한다. 오류가 나오면 파일과 노드 이름을 확인한다. 필수 출구 순환, 미연결 문, 중복 ID, 시작점과 박스 겹침, 용량 초과 등을 거부한다. 통행 가능성 전체는 자동 판정하지 않는다.
- `make level-run STAGE=76`으로 직접 실행한다. `make test-editor-levels test-levels`로 임시 프로젝트에서 편집과 분기 동작을 검사한다. `make pc package`로 두 플랫폼을 빌드한다.
- 한 장면 최대 32개 마커, 전체 256장면과 2,048개 마커다. 제목과 NPC 자유 입력은 인쇄 가능한 ASCII다. 기존 한국어 UI는 사전 생성 글리프를 쓴다.
- [변환기](../../runtime/iso/level_export.gd)와 [네이티브 로더](../../runtime/iso/levels.h)가 DLV3를 공유한다. 헤더 8바이트, 장면당 46바이트와 조명 88바이트, 마커당 92바이트를 쓴다. 면 법선 표 뒤에 32비트 손상 검사값을 둔다. DLV1과 DLV2도 읽을 수 있다. PC32와 ARM 모두 리틀 엔디언이다. 게임은 GDScript 없이 C와 Dumlet으로 처리한다.

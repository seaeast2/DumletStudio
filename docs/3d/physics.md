# 03 · 충돌 편집과 시험

## 바늘문 전장

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make physics-demo
```

| 사격을 가로막는 문 | 왼쪽 발판을 밟은 뒤 |
|---|---|
| ![닫힌 문](ph-closed.png) | ![열린 문](ph-open.png) |

`levels/stage_077.tscn`은 별도 시험 전장이다. 궁수로 시작해 Z로 북쪽 사수를 공격하면 빨간 문이 화살을 막는다. 왼쪽 청록색 원에 들어가면 문이 열리고, 북쪽 선을 넘을 때 경험치 5를 한 번 받는다. 문을 사이에 두고 적의 사격과 회피도 확인할 수 있다. Q로 종료한다. 미리보기는 `build/preview.sav`를 사용한다. 본편의 출구를 편집해 이 구역으로 연결할 수도 있다.

Godot에서는 `make editor`로 프로젝트를 열고 전장 장면을 선택한다. **Project → Tools → Dumlet 3D → Play with Colliders**로 디버그 선을 켠다. 빨간색은 벽, 금색은 이동체, 청록색은 감지 영역이다. 임의의 다른 전장은 `make level-debug STAGE=76`으로 확인할 수 있다. **Play Current Level**은 일반 미리보기다. 디버그 선은 PC 전용이다.

## Inspector 속성

![Godot에서 선택한 감지 영역과 레이어 설정](ph-inspector.png)

| 속성 | 편집 방법 |
|---|---|
| Body Mode | 역할이 정한다. Box는 고정 장애물, NPC와 Trigger는 감지 전용, Player·Enemy·Boss는 이동 원이다. |
| Area | X와 Z 전체 폭이다. 1 Godot 단위는 16월드 단위이고 최소 폭은 0.0625다. 홀수 폭의 여분 1단위는 양의 방향에 붙는다. |
| Sensor Shape | Trigger에서 Rectangle, Circle, Segment X, Segment Z를 선택한다. 선분은 지정한 축의 Area 길이를 사용하고 다른 축의 폭은 0으로 변환한다. 자유 각도 회전은 지원하지 않는다. |
| Radius | 원의 반지름이다. 0은 기본값이다. 플레이어와 일반 적은 0.375, 보스는 0.625, 원형 트리거는 1, NPC는 3이다. 사람과 벽의 이동 한계는 기존 전장 경계도 적용한다. |
| Base Y / Collision Height | 하단과 높이다. 기본값은 0과 1.5다. 위와 아래가 맞닿기만 하면 통과한다. 적 탄환의 높이는 10/16, 원거리 즉시 공격의 기준 높이는 14/16이다. |
| Collision Layer | 0이면 역할 기본값이다. Wall 1, Player 2, Enemy 4, Shot 8, Sensor 16이다. |
| Collision Mask | 반응할 상대 레이어를 고른다. 기본은 전체 선택이다. 양쪽 마스크가 서로의 레이어를 허용해야 한다. 예를 들어 문에서 Shot을 해제하면 총알과 원거리 공격을 통과시킬 수 있다. |
| Gate / Effect / Value | 1~15번 문에 같은 번호의 Open gate 트리거를 연결한다. 0번 문은 고정이다. Give XP는 입장마다 한 번만 보상한다. |

수평 좌표와 높이는 월드 단위로 반올림한다. Y 이동, 스케일 변경, 충돌체 회전, 음수 크기 및 잘못된 필터는 변환기에서 거부한다. 충돌 높이는 Base Y로 조절한다. Inspector 가이드와 게임의 디버그 선은 각각 편집용 형태와 지면 투영을 보여준다. DLV2는 기존 마커 뒤에 8바이트를 추가한다. 로더는 DLV1도 기본 물리 설정으로 읽는다.

## C에서 사용하는 방법

`runtime/iso/physics.h`와 `physics.c`를 사용한다. Studio의 project.mk를 포함하기 전에 `PHYSICS := 1`을 지정하면 PC와 ARM에 같이 빌드된다. 월드 하나를 할당하고 ph_reset으로 초기화한다. 좌표는 −8192~8191, 질의 반지름은 0~1024다. 각 물체에 안정된 번호를 부여한다.

- `ph_set`으로 0~63번 정적 물체와 64~127번 동적 물체를 등록·갱신한다. 영역은 최소와 최대 XZ다. 점에 반지름을 지정하면 원이 되고, 한쪽 길이만 0이면 선분이다. 등록 용량은 고정이며 슬롯을 재사용하면 이전 위치를 인덱스에서 제거한다.
- `ph_ray`, `ph_sweep`, `ph_overlap`은 월드의 hits 배열을 다시 쓴다. 반환값은 접촉 개수이고 잘못된 질의는 −1이다. 가장 이른 충돌이 먼저 오고 동률이면 ID가 작은 쪽이 먼저다. 이동 시간 0~65536은 이번 변위의 0~100%다.
- `ph_move`는 초기 겹침을 해소한 뒤 원을 움직이고 충돌면의 접선 방향으로 남은 변위를 보낸다. 한 번에 최대 네 번 미끄러지고 겹침 보정은 최대 여덟 번 시도한다. 실패하면 원래 위치를 유지한다. 오류 비트 PH_BAD_ID, PH_BAD_SHAPE, PH_STUCK, PH_BAD_PATH는 초기화 전까지 남는다.
- `ph_events`는 동적 방문자 하나의 이동 전후 좌표로 정적 센서 통과를 검사한다. 진입·유지·이탈을 구분하고 한 틱에 통과하면 진입과 이탈을 모두 보낸다. 방문자별로 events를 읽은 뒤 `ph_remove`로 제거를 예약하고 `ph_commit`으로 반영한다. Wick Tide는 주인공의 구간을 검사해 발판을 처리한다.
- 실제 게임에서 몸체 간 피해와 분리 간격은 전투 규칙이 정한다. 캐릭터끼리 물리적으로 밀어내는 전신 강체 시뮬레이션은 포함하지 않는다. 카메라와 스켈레탈 애니메이션은 충돌 시계에 관여하지 않는다.

## 재현 명령

```bash
make test-physics test-editor-levels test-levels test-travel
make test test-visibility test-sanitize test-rig-audit
make package
# QEMU_ARM에 qemu-arm 실행 파일 경로를 지정한 환경에서 실행
bash tests/physics-cost.sh
for job in replay mage archer pier; do
    bash tests/physics-replay.sh "$job"
done
```

비교 스크립트는 PC와 ARM에 새 저장 공간을 각각 만들고 입력 재생 로그와 최종 체크포인트를 비교한다. `physics-cost.sh`는 고정 입력 10,000건과 64개체 처리 시간을 세 번 측정한다. 비용은 물리 질의와 이동·인덱스 갱신에 한정된다. 화면 출력과 전체 게임 로직은 별도다.

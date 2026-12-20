# Wick Tide 스켈레탈 애니메이션 사용법

![세 직업의 네이티브 재생 화면](keeper.gif)

## Godot에서 포즈 확인하기

![Player의 Inspector에서 포즈 설정](rig-editor.png)

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make editor
```

1. `levels/stage_076.tscn`을 열고 **Player**를 선택한다. F로 초점을 맞추고 휠로 거리를 조절한다.
2. **Preview Class**에서 전사·마법사·궁수를 선택한다. **Preview Action**과 **Preview Percent**는 편집기 한 장면을 확인하는 용도다. **Clip Set**은 실행 시 사용하는 동작 모음이다. Auto는 현재 직업, Legacy는 이전 절차적 포즈를 쓴다.
3. 저장하고 **Project → Tools → Dumlet 3D → Play Current Level**을 실행한다. 이때만 Preview Class로 시작한다. 일반 캠페인은 선택한 직업을 유지한다. Clip Set 변경은 해당 전장의 실제 게임에도 반영된다. 미리보기 저장 파일은 `build/preview.sav`다.
4. 키프레임을 고치려면 `rigs/keeper.tscn`을 열고 **AnimationPlayer**에서 `warrior_walk` 또는 `warrior_attack`을 재생한다. Rig 아래 Model0은 전사, Model46은 마법사, Model47은 궁수다. 원하는 메시만 보이게 바꿔 확인한다. 장착 무기는 네이티브 실행 시 현재 장비에 따라 붙는다.
5. 저장 후 `make level-run STAGE=76` 또는 `make pc package`를 실행한다. `build/rig.bin`은 자동 재생성된다. `make rig-gallery`는 OpenGL ES로 100프레임을 출력한다. Pillow가 있다면 `python3 tools/rig-gallery.py`로 GIF를 묶는다.

## 제작 규약

| 항목 | DSK1 규약 |
|---|---|
| 공간 | Y 위, 캐릭터 정면 +Z, 키 1단위. Q7 원본 모델에서 키 128을 기준으로 한다. 장면 아래 Skeleton3D와 그 아래 각 메시의 로컬 변환은 항등이어야 한다. |
| 본 | 1~32개, 단일 루트, 부모 우선 순서. 반사나 비균일 스케일은 미리 베이크한다. Hand, Shield, String 세 본이 무기, 방패, 활시위의 위치와 방향을 제공한다. |
| 모델 | Model 뒤에 정수 ID를 붙인다. `assets/tide.mesh`의 같은 번호 메시와 Q7 좌표가 일치해야 한다. 겹쳐진 정점의 가중치가 다르면 실패한다. 영향을 많이 주는 2개만 남기고 합계를 255로 맞춘다. 변환 로그에서 버려진 최대 비중을 확인한다. |
| 동작 | AnimationPlayer 하나에 `warrior`, `mage`, `archer` 접두사와 `idle`, `walk`, `attack`, `skill`, `hit`, `die`, `dash`를 밑줄로 잇는다. 예를 들어 `archer_skill`이다. 대기와 이동은 선형 반복, 나머지는 마지막 프레임에서 멈춘다. |
| 트랙 | Skeleton3D 본에 대한 위치와 회전만 허용한다. 수평 루트 이동은 기존 게임이 처리한다. 게임 틱당 한 프레임, 최대 240프레임이다. 위치는 Q10, 부호를 맞춘 단위 쿼터니언은 Q14다. 정지 트랙은 생략하거나 한 키로 저장한다. |

애니메이션 시간은 렌더된 프레임 수와 독립적이다. 우선순위는 사망, 회피, 피격, 기술, 공격, 이동, 대기 순이다. 기본 공격은 기존 판정이 즉시 발생하므로 첫 샘플에 접촉 자세를 둔다. 공격과 기술 전환을 담당하는 타이머는 각각 6틱과 11틱이다. 실제 표시 시간은 같은 틱의 타이머 감소와 상태 중단에 따라 짧아질 수 있다. 원거리 적의 걷기 포즈는 10Hz로 갱신한다. 효과 표시와 공격 판정은 기존 20Hz를 따른다.

## FBX가 준비되면

1. GAssetVault MCP에서 파일 ID, 버전, 라이선스 범위와 원본 해시를 확인하고 별도 작업 폴더로 가져온다. 현재 시험용 애니메이션은 게임에 있는 저폴리곤 메시를 사용해 직접 제작했다. 제출 예정인 FBX와의 호환성은 아직 검증하지 않았다.
2. Godot에서 FBX를 임포트한다. 원본과 대상의 기준 자세, 축, 단위, 본 이름과 부모 순서를 대조한다. 애니메이션 전용 파일은 기존 Keeper 리그에 리타게팅한 뒤 트랙 경로를 대상 본으로 맞춘다. 다른 기준 자세의 트랙을 그대로 붙이지 않는다.
3. 모델까지 교체할 경우 `tools/bake.py`에서 정적 메시 뱅크를 다시 제작하고 동일한 Q7 좌표의 스킨을 연결한다. 전체 메시를 바꾸면 기존 포즈도 새 기준 자세에 맞춰 조정한다. 편집용 장면은 `rigs/keeper.tscn`에 유지한다. `tools/create_rig.gd`는 최초 시험 리그 생성용이며 저장된 장면을 덮어쓰지 않는다.
4. 키와 소켓을 점검하고 아래 테스트를 실행한다. 파일 누락, 잘못된 소켓, 역바인드 불일치, 용량 초과는 빌드 실패다. 특정 클립만 빠진 경우에는 해당 동작을 기존 포즈로 표시한다. 누락된 클립은 변환 로그에서 확인하고 전체 동작 검사 전에 복원한다.
5. SD 배포 ZIP에는 변환한 `rig.bin`과 기존 뱅크가 들어간다. 런타임에서 FBX를 읽지 않는다.

```bash
make test-rig-export test-rig test-rig-audit test-editor-levels
make test-visibility test test-sanitize
make package
# qemu-arm 경로를 환경에 맞게 지정한다.
QEMU_ARM=$(command -v qemu-arm) make test-arm
```

`test-rig-audit`는 애니메이션 도입 전 세 직업의 입력 재생 로그 해시와 대조한다. 기존 전투와 구역 구성에 대한 회귀 기준이다. 실제 게임 규칙을 고칠 때는 변경 내용을 확인한 뒤 별도로 기준을 갱신한다.

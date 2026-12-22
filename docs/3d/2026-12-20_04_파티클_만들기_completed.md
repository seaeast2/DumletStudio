# 04 · 파티클 만들기

![바늘문에서 문에 막힌 화살, 검의 궤적, 마법 공격을 차례로 재생](particles.gif)

PC32의 OpenGL ES 1.1 화면을 초당 20장으로 녹화한 시험 장면이다. 같은 전장에서 세 직업을 순서대로 불러온다. 왼쪽 횃불은 한 번 오른쪽으로 움직이고 이전 위치의 불씨는 수명이 끝날 때까지 떠오른다.

## 첫 횃불

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make editor
```

1. Godot에서 `levels/stage_077.tscn`을 연다. **WestTorch**의 Inspector에서 **Particles**를 펼친다. 새로 만들려면 **Project → Tools → Dumlet 3D → Add Emitter**를 선택하고 **Anchor**를 **Torch**로 바꾼다.
2. Y를 1.4 정도로 두고 X와 Z를 옮긴다. Torch에서는 불씨의 높이에 맞춰 횃대가 지면부터 그려진다. 불씨만 필요하면 World를 사용한다.
3. **Preview Tick**을 0에서 16까지 바꿔 첫 불꽃이 떠오르는 모양을 살펴본다. **Seed**를 고정하면 같은 모양으로 돌아올 수 있다. 잘못된 값은 노드 경고로 알려 준다. 내보내기 검사도 통과해야 게임 데이터가 교체된다.
4. **Play Current Level**을 선택한다. 궁수로 Z를 누르면 화살이 닫힌 문에서 부딪힌다. 왼쪽 청록색 발판으로 가면 불꽃이 튀며 문이 열린다. 다시 Z로 사격하고 Q로 종료한다. 터미널에서는 `make level-run STAGE=77`로 시작한다. 미리보기 저장은 `build/preview.sav`를 사용한다.

![Godot에서 편집 중인 방출기](fx-inspector.png)

## 설정 단위와 예제

| Inspector 항목 | 사용법 |
|---|---|
| Anchor | World와 Torch는 장면 좌표를 쓴다. Hand, Blade Tip, Bow String, Right Foot, Left Foot은 재생 중 주인공을 따라간다. 소켓 기준 오프셋은 월드 축 방향이다. 첫 설정은 위치를 (0, 0, 0)으로 둔다. |
| Shape / Space | Point는 한 점에서 퍼지고 Ring은 반지름 6인 원에서 퍼진다. Cone은 좁게 솟는다. World에서는 나온 입자가 자리에 남고 Local에서는 이미 나온 입자도 방출기의 이동량만큼 함께 이동한다. |
| Rate / Burst | 초당 0~80개와 시작 시 0~48개. 두 값 중 하나는 양수여야 한다. 시작할 때 화면 밖이면 첫 Burst는 생략한다. |
| Lifetime Ticks | 1~100틱. 20틱은 1초다. |
| Min Speed / Max Speed / Gravity | 월드 1단위의 1/16을 기준으로 속도는 틱당 0~128, 중력은 틱마다 수직 속도에서 빼는 값으로 -16~16이다. Godot 1단위는 월드 16단위다. |
| Start / End Size, Color | 크기 0~16과 RGBA를 8단계로 변환한다. 끝 색의 알파를 0으로 하면 사라진다. |
| Blend / Trail | Alpha는 반투명, Add는 빛을 더한다. Trail은 직전 위치와 현재 위치를 잇는다. |
| Priority | 0~3. 포화 시 낮은 우선순위부터 교체하고 같은 우선순위만 남으면 새 요청을 생략한다. |

- **횃불**은 WestTorch를 복제하고 Seed를 바꿔 만든다. 기본값은 Cone, 초당 32개, 수명 18틱, 중력 -1이다.
- **물결**은 Spring을 복제한다. Ring, 초당 12개, 수명 22틱, 청록에서 투명으로 변하는 Alpha 효과다.
- **서리 검**은 새 Emitter의 Anchor를 Blade Tip으로 설정한다. Space는 World, 색은 하늘색에서 투명, Rate는 40, Burst는 0, 수명은 6틱, 두 속도와 중력은 0으로 둔다. Player의 Preview Class를 Warrior로 바꿔 확인한다.

편집기 미리보기는 한 방출기의 정지 표본이다. 궤적은 길쭉한 사각형으로 근사한다. 움직이는 소켓의 경로, 물체에 가려지는 부분, 여러 방출기가 풀을 공유하는 결과는 게임에서 확인한다. Wick Tide의 발 위치는 Keeper 리그의 LegR과 LegL 피벗에서 발바닥까지의 거리를 적용해 계산한다. 다른 리그를 연결하면 뼈 순서와 길이를 함께 확인한다.

## 게임과 렌더러

장면 방출기는 DLV3의 9번 마커에 담긴다. 92바이트 레코드 중 문자열 자리 64바이트에 12바이트 설정과 8개의 크기·RGBA 키를 넣는다. 전투는 게임의 `effects.h`에 있는 공통 효과 ID로 피격, 회복, 발판, 물보라, 먼지와 무기 효과를 호출한다. 소켓 표본은 전투 틱에서 구한다. 검 끝은 무기 메시에서 손잡이 원점과 가장 먼 정점을 사용한다. 충돌 지점은 물리 엔진의 첫 접촉 시간으로 보간한다. 이미 처리한 틱의 무기 궤적은 다시 생성하지 않는다.

공용 C 모듈은 `runtime/iso/fx.h`와 `fx.c`다. Makefile에서 `PARTICLES := 1`을 project.mk 앞에 선언한다. `fx_reset` 후 `fx_step`과 `fx_source`를 틱마다 한 번 호출한다. 한 번만 발생하는 효과는 `fx_emit`과 `fx_line`을 쓴다. 사양은 `fx_valid`로 확인하고 해당 입자가 사라질 때까지 메모리에 유지한다. `fx_draw`는 불투명 메시 뒤, HUD 앞에서 호출한다. GL은 깊이 검사를 유지하고 쓰기만 잠시 끈다. CPU는 같은 좌표를 RGB565 점과 선으로 그린다.

성능 표시를 켜면 FX에 현재 수와 상한, GL에 추가 제출 횟수가 나온다. 기본 128개, 간소화 48개다. 섬광 감소는 가산 혼합을 끄고 알파를 1/3로 줄인다. `WICK_FX_OFF=1`은 파티클 풀만 끄는 비교 옵션이다. 공격 예고선과 실제 투사체는 독립적으로 남는다.

| 기본 | 간소화 |
|---|---|
| ![기본](fx-full.png) | ![간소화](fx-lite.png) |
| 섬광 감소 | 풀 끔 |
| ![섬광 감소](fx-reduced.png) | ![풀 끔](fx-off.png) |

## 재현

```bash
make test-editor-levels test-levels test-fx
make fx-gallery
python3 tools/fx-gallery.py  # Pillow 필요
make test-rig-audit
WICK_FX_OFF=1 bash tests/rig-audit.sh
make test-fx-arm  # qemu-arm 또는 QEMU_ARM 환경 변수 필요
bash tests/physics-replay.sh archer
```

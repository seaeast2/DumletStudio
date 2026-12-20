# 05 · 횃불과 접촉 그림자

![열리는 문과 움직이는 조명, 마법사의 공격](lighting.gif)

바늘문에서 왼쪽 횃불을 움직이고 마법사가 발판을 밟아 문을 연 뒤 사격하는 PC32 OpenGL ES 1.1 시험 영상이다. 효과가 잘 보이도록 같은 카메라를 유지했다.

## 77번 전장에서 시작하기

```bash
cd ~/works/caanoo-projects/caanoo-diablo
make editor
```

1. Godot에서 `levels/stage_077.tscn`을 연다. 루트의 **Lighting → Sky**를 Day, Dusk, Cave 순으로 바꾼다. Custom에서는 환경색과 방향광 색, 방향, 세기를 지정한다. Sun Direction은 표면에서 광원을 향하는 벡터다.
2. **WestTorch**를 선택하고 W를 눌러 문을 따라 움직인다. 방출기의 Anchor가 Torch이면 횃대와 불꽃, 점광원이 함께 이동한다. **Point Light**에서 반경과 색, 밝기를 조절한다.
3. 불꽃 없이 빛만 추가하려면 **Project → Tools → Dumlet 3D → Add Point Light**를 선택한다. 왼쪽 발판의 **MoonWell**이 정적 점광원의 예다. Dynamic을 해제하면 깜빡임 없이 지면에 빛을 굽는다.
4. **Lighting Preview**는 저장 후 네이티브 PC 게임의 바닥 조명과 접촉 그림자만 표시한다. 실제 전투는 계속 진행된다. **Play Current Level**로 캐릭터와 HUD를 함께 확인한다. 기본 궁수로 Z를 누르면 닫힌 문이 사격을 막는다. 왼쪽 청록색 원을 밟아 문을 열고 다시 쏜다. Q로 종료한다.
5. 마법사의 순간광은 Player의 Preview Class를 Mage로 바꿔 확인한다. 섬광 감소를 선택하면 주문 순간광과 횃불 밝기 진동이 멈춘다.

![점광원의 반경, 색과 세기를 지정하는 Inspector](light-inspector.png)

| 낮 | 황혼 |
|---|---|
| ![낮](light-day.png) | ![황혼](light-dusk.png) |
| 동굴 | 바닥 조명과 접촉 그림자 |
| ![동굴](light-cave.png) | ![조명 미리보기](light-preview.png) |
| 조명 끔 | 정적 조명 |
| ![조명 끔](light-off.png) | ![정적 광원](light-static.png) |
| 고대비 위험 표시와 섬광 감소 | CPU에서 광원 8개를 겹친 시험 |
| ![고대비](light-contrast.png) | ![CPU](light-cpu.png) |

## Inspector 값

| 항목 | 의미 |
|---|---|
| Ambient Color / Sun Color / Sun Strength | Custom 환경색과 방향광 한 개의 색, 세기 0~2. 방향 벡터의 길이는 0보다 커야 한다. |
| Contact Opacity / Receive Shadows | 전장의 접촉 그림자 농도 0~100과 표시 여부 |
| Cast Contact | 주인공, 적, 보스, NPC와 소품의 접촉 그림자. Box에서는 빛과 그림자를 가로막는지 지정한다. 문이 열리면 차단도 해제된다. |
| Receive Contact | Floor에서 끄면 해당 영역에는 접촉 그림자가 생기지 않는다. 기본 지형이 없는 월드 바깥도 제외한다. |
| Radius / Color / Power | 반경 0.5~8, RGB, 밝기 0~255. Godot 1단위는 게임 16단위다. 높이가 반경 이상이면 빛이 지면까지 닿지 않는다. |
| Flicker / Dynamic | 동적 광원의 진폭 0~64. 기본은 4개, 간소화는 1개를 선택한다. 주문도 한 자리를 쓰며 직전 선택에 가산점을 줘 작은 이동 때 교체되는 현상을 줄인다. |

## 실행과 비교

```bash
make level-run STAGE=77
make light-preview STAGE=77
WICK_LIGHT=off make level-run STAGE=77
WICK_LIGHT=static make level-run STAGE=77
WICK_CONTRAST=1 make level-run STAGE=77
```

고대비 모드는 위험 원에 밝고 어두운 이중 윤곽을 더하고 지뢰에는 X를 표시한다. 카누에서는 실행 파일 옆에 빈 `contrast.flag`를 두면 켜진다. 미리보기는 `build/preview.sav`를 사용한다.

## 데이터와 한계

- Godot의 OmniLight3D와 DirectionalLight3D는 배치용 미리보기다. 최종 색은 **Play Current Level**에서 확인한다. 게임의 ES와 CPU가 같은 정수 계산과 RGB565 색을 사용한다.
- DLV3 변환기는 메시 삼각형의 법선을 27가지 방향으로 양자화하고 장면마다 방향광 보정 색을 만든다. 기존 뱅크에 남아 있는 낮의 명암을 기준으로 보정한다. 원본 재질과 물리 기반 광량을 복원하지는 않는다. 메시 뱅크의 기본 위치는 `res://assets/tide.mesh`이며 프로젝트 설정 `dumlet/lighting/bank`로 변경할 수 있다. 뱅크가 없으면 방향 정보 없이 환경색을 쓴다.
- 바닥은 점광원마다 월드 좌표의 33×33 감쇠 격자를 보관한다. 광원 이동 시 해당 광원의 격자만 갱신한다. 문 개폐로 차단 구조가 바뀌면 격자를 무효화한다. 정적 조명은 카메라와 지형이 그대로인 동안 배경에 남는다. 동적 조명은 매 프레임 영향을 받는 화면 구간만 합성한다.
- 캐릭터는 대표 위치의 점광원 세기와 원래 메시의 면 방향을 쓰며 동굴에서도 윤곽을 볼 수 있도록 최저 밝기를 둔다. 주인공은 두 발의 가운데, 적은 충돌체 기준점에 부드러운 접촉 그림자를 그린다. 높이가 올라갈수록 그림자가 옅어지고 36 월드 단위에서 사라진다. 현재 게임에는 별도 점프 조작이 없어 높이 검사는 시험 코드에서 수행했다.
- 바닥은 평면이다. 벽은 충돌 직사각형으로 보수적으로 가림을 판정한다. 전신 실루엣 투영, 메시 사이의 실시간 섀도 맵과 다층 바닥은 지원 범위 밖이다.

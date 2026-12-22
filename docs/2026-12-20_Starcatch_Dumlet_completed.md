# Starcatch · Dumlet 게임 로직 실험

- [x] Dumlet으로 별 낙하, 좌우 이동, 충돌, 점수와 라운드 전환 작성
- [x] Godot에서 DVM과 입력을 실시간으로 주고받고 PC32와 같은 스크립트 실행
- [x] 별 놓침, 5개 받기, 다음 라운드와 ARM 빌드 검증

## 검증 기록

- [게임 소스](../godot/scripts/starcatch.dum)와 [실행 화면](cloudpost/starcatch.png). `./cloudpost.sh play`로 시작한다.
- Godot 4.4.1에서 320×240 장면과 640×480 확대 창을 확인했다. 창에서 점수 획득, 방향키 이동, Esc 종료를 확인했다.
- [자동 검사](../tests/starcatch.py)는 실제 VM에 키를 보내 양 끝 경계, 놓친 별, 다섯 개 획득, 승리 표시와 초기화를 검증한다.
- PC32 실행 및 ARM ELF 검사 성공. 네 샘플을 포함한 ZIP 12개 항목을 검증했다. 카누 실기 구동은 미확인이다.

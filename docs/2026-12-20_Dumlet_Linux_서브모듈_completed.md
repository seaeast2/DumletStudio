# Dumlet Linux 포팅과 Studio 서브모듈 통합

## 목표

Dumlet 원본 저장소에서 Windows와 Linux 소스를 함께 관리하고, Studio가 검증한 버전을 재현할 수 있게 한다.

## 작업 결과

- [x] [Linux 빌드와 DVM 이식](https://github.com/seaeast2/dumlet/commit/9a5d4087f7cf5d6eaebf188fde253a7b1cae5d25)을 Dumlet에 반영했다. GNU Make 빌드, 정적 FFI, 숫자 로케일과 ARM 비정렬 접근 처리를 포함한다.
- [x] [GPH GCC 경고를 정리한 커밋](https://github.com/seaeast2/dumlet/commit/1da005ce182f24404d93eba982c8d23c6e46b0fc)을 `vendor/dumlet` 서브모듈로 고정했다. RapidJSON은 기존 헤더를 사용한다.
- [x] [복제와 복원 방법](../README.md)과 [Dumlet 갱신 절차](../vendor/README.md)를 기록했다.

## 검사 결과

| 검사 | 결과 |
|---|---|
| `make -C vendor/dumlet test` | 배열 예제에서 100 출력 |
| `./cloudpost.sh all` | UTF-8과 숫자 변환, Starcatch 조작과 라운드 초기화, 네 샘플의 PC32와 오프라인 29번째 프레임 일치, ARM EABI4 빌드 및 ZIP 12개 파일 확인 |
| `./cloudpost.sh frames` | Godot 4.4.1에서 Dawn, Flight, Moonwake, Starcatch의 320×240 화면 변화 확인 |
| `make sanitize` | 네 샘플 각각 180프레임에서 ASan과 UBSan 검사 통과. 누수 검사는 제외 |

Windows Visual Studio 빌드와 카누 실기 실행은 이번 검증 범위에 포함되지 않았다.

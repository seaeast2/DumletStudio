# Dumlet Studio

Godot에서 장면을 편집하고 [Dumlet](https://github.com/seaeast2/dumlet)으로 게임 로직을 작성하는 레트로 게임 개발 도구입니다. 첫 지원 대상은 320×240 화면을 사용하는 GPH Caanoo입니다.

| Starcatch · 별 받기 | Moonwake · 달빛 항해 |
|---|---|
| ![Starcatch](docs/cloudpost/starcatch.png) | ![Moonwake](docs/cloudpost/moonwake.png) |

## 시작하기

Ubuntu 24.04 x86_64와 WSL2에서 개발했습니다. 기본 검사는 GPH SDK나 Godot 없이 실행할 수 있습니다. GNU Make, C++17 지원 g++, gcc, Python 3, Perl과 Compress::Zlib이 필요합니다.

```bash
git clone --recurse-submodules https://github.com/seaeast2/DumletStudio.git
cd DumletStudio
./cloudpost.sh check
```

`./cloudpost.sh check`는 서브모듈에서 Linux용 Dumlet 컴파일러와 DVM을 빌드하고 네 샘플의 렌더링과 Starcatch의 게임 규칙을 검사합니다.

이미 복제한 저장소에서는 다음 명령으로 Studio가 지정한 Dumlet 버전을 받습니다. 이후 `git pull`로 Studio를 갱신한 뒤에도 같은 명령을 실행하세요.

```bash
git submodule update --init --recursive
```

## Godot에서 플레이하기

Linux용 Godot 4.4.1을 프로젝트 안에 설치하려면 다음 명령을 사용합니다. 다운로드에는 curl, SHA-512 검사 도구와 Perl의 IO::Uncompress::Unzip이 필요합니다. 이미 Godot 4.4.1이 있다면 `GODOT` 환경 변수에 실행 파일의 절대 경로를 지정해도 됩니다.

```bash
bash scripts/get-godot.sh
./cloudpost.sh play
```

**Starcatch**에서 좌우 방향키로 별 다섯 개를 받고 Esc로 종료합니다. [Dumlet 코드](samples/starcatch.dum)를 수정한 뒤 play를 다시 실행하면 변경 사항이 반영됩니다. 에디터를 열려면 `./cloudpost.sh editor`를 사용합니다.

Godot은 Starcatch 실행 시 Linux DVM 프로세스와 입력과 위치를 주고받습니다. 다른 세 샘플의 Godot 미리보기는 DVM이 미리 기록한 동작을 재생합니다. SDL 플레이어는 네 샘플 모두에서 DVM을 직접 실행합니다.

## 카누용 빌드

카누용 빌드에는 별도로 확보한 GPH Linux SDK와 32비트 실행 환경이 필요합니다. 원본 파일을 `warehouse/GPH_SDK-10.08-Linux.7z`에 놓고 `bash setup.sh`로 준비한 뒤 `./cloudpost.sh arm`을 실행합니다. 전체 PC32 비교 검사와 SD 카드 ZIP 생성은 [Cloudpost 실행 안내](docs/cloudpost/README.md)를 참고하세요.

Godot과 PC에서 실행을 확인하고 ARM 실행 파일 형식을 검사했습니다. 카누 실기 동작은 아직 확인하지 못했습니다.

## 저장소 구성

| 경로 | 내용 |
|---|---|
| `godot/` | 편집 가능한 장면, 미리보기, 내보내기 도구 |
| `samples/` | Dumlet 스크립트와 SDK 없이 검사할 수 있는 장면 데이터 |
| `runtime/` | DVM 호스트와 소프트웨어 2D·3D 렌더러 |
| `scripts/`, `tests/` | 빌드, 패키징, 동작 검사 |
| `vendor/` | [Dumlet 서브모듈과 RapidJSON](vendor/README.md) |
| `docs/` | 실행 방법, 화면 예시, 개발 기록 |

`warehouse/`, `build/`, `dist/`는 로컬 전용입니다. SDK, 펌웨어, 빌드 결과물, Godot 실행 파일은 저장소에 포함하지 않습니다.

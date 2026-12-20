# 빌드 의존성

- [Dumlet](https://github.com/seaeast2/dumlet)은 `vendor/dumlet`에 연결한 Git 서브모듈이다. Studio가 사용하는 버전은 상위 저장소의 커밋에 기록된다.
- [RapidJSON v1.1.0](https://github.com/Tencent/rapidjson/tree/v1.1.0)의 헤더와 [라이선스](rapidjson/license.txt)를 포함한다. Dumlet의 Makefile이 이 헤더를 자동으로 찾는다.

## 빌드 확인

Studio 루트에서 실행한다. 배열 예제의 예상 출력은 `100`이다.

```bash
git submodule update --init --recursive
make -C vendor/dumlet -j2 test
```

Linux에서는 컴파일러와 DVM 실행기를 빌드한다. Studio의 SDL 플레이어는 `vm.mk`를 통해 DVM을 직접 포함한다. Linux용 할당기는 단일 스레드에서 실행하는 용도다. 신뢰할 수 있는 로컬 스크립트를 사용한다.

Godot 확장은 `embed/build.mk`로 같은 인터프리터의 내장용 객체를 별도로 빌드한다. Studio 루트에서 `make test-dvm-embed`를 실행하면 내장 API와 중단·재개를 검사한다.

## 버전 갱신

내장 DVM은 Dumlet의 `main`에 포함되어 있다. `.gitmodules`의 `branch = main`은 원격 갱신에 사용할 브랜치를 지정한다. 일반 복제와 복원에서는 Studio에 기록된 커밋을 사용한다.

Dumlet 소스를 수정할 때는 서브모듈에서 브랜치를 만들고 변경을 Dumlet 저장소에 먼저 반영한다. Studio에서 새 버전을 채택할 때는 다음 순서로 검증한다. 작업 중인 변경이 없는 상태에서 실행한다.

```bash
git -C vendor/dumlet fetch origin
git -C vendor/dumlet switch main
git -C vendor/dumlet pull --ff-only origin main
make test-dvm-embed check test-dumlet-godot
make test-dumlet-editor  # 그래픽 환경 필요
make pc32 arm  # 32비트 SDL 및 GPH SDK 필요
git add vendor/dumlet
git diff --cached --submodule
```

변경 내역을 확인한 뒤 Studio에 커밋한다. 일반적인 설치나 복원에는 `git submodule update --init --recursive`만 필요하다.

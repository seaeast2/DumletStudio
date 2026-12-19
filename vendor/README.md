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

### 내장 DVM 개발 버전 복원

내장 API를 포함한 `fbb6f64`가 Dumlet 원격에 올라가기 전에는 이 작업 공간의 `build/dumlet-embedded.bundle`이 필요하다. 이 파일은 `1da005c` 이후의 여섯 커밋을 담은 증분 번들이다. 새 복제본에서 기존 `1da005c`를 받은 서브모듈에 로컬 변경이 없을 때 다음과 같이 복원한다. 번들은 새 Studio 루트의 `build/` 아래에 둔다.

```bash
git -C vendor/dumlet bundle verify "$PWD/build/dumlet-embedded.bundle"
git -C vendor/dumlet fetch "$PWD/build/dumlet-embedded.bundle" studio-embedded-dvm
git -C vendor/dumlet switch --detach fbb6f640071235ffd5b168da642e4971528266ab
make test-dvm-embed
```

## 버전 갱신

Dumlet 소스를 수정할 때는 서브모듈에서 브랜치를 만들고 변경을 Dumlet 저장소에 먼저 반영한다. Studio에서 새 버전을 채택할 때는 다음 순서로 검증한다. 작업 중인 변경이 없는 상태에서 실행한다.

```bash
git -C vendor/dumlet fetch origin
git -C vendor/dumlet switch --detach origin/main
./cloudpost.sh check
git add vendor/dumlet
git diff --cached --submodule
```

변경 내역을 확인한 뒤 Studio에 커밋한다. 일반적인 설치나 복원에는 `git submodule update --init --recursive`만 필요하다.

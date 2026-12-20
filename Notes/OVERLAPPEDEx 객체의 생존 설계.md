# `OVERLAPPEDEx` 객체의 생존 설계

`OVERLAPPEDEx`의 수명 보장은 어려운 문제입니다.

`OVERLAPPEDEx`는 `ClientSession`에서 수명에 간섭을 하게 되지만,
`OVERLAPPEDEx`는 결국 비동기 I/O의 완료에 종속적으로 삭제가 되어야 합니다.

정확히는,

> `OVERLAPPEDEx`가 삭제되어도 좋은 시기는
> 해당 객체를 활용한 비동기 I/O가 종료되었을 때이다.

라고 할 수 있겠습니다.

이래서 이게 어렵습니다.
`OVERLAPPEDEx`의 삭제는 `ClientSession` 쪽에서 트리거하는데,
`OVERLAPPEDEx`가 삭제되어야하는 시점은 `IOCPCore`쪽에 의존성이 있습니다..

결국 중요한건,

> `ClientSession`이 트리거하지만 `IOCPCore`의 비동기 I/O에 의존성을 가지고
> `OVERLAPPEDEx` 객체를 소멸시킬 수 있냐.

> `ClientSession`이 `OVERLAPPEDEx` 객체의 소멸을 트리거할 때
> `IOCPCore`의 비동기 I/O가 완전히 종료된 시점이라는 것을 보장할 수 있냐.

입니다.

아참참, 그리고 전제는

> 모든 비동기 송신은 한 번에 하나만 실행될 수 있고,
> 모든 비동기 수신도 한 번에 하나만 실행될 수 있다.

입니다. 이거 전제가 필요해요.

## 첫 번쨰 방법(폐기됨)

`OVERLAPPEDEx` 객체는 `ClientSession`보단 `IOCPCore` 쪽에서 수명을 보장해줘야 한다고 생각합니다.
`OVERLAPPEDEx` 객체는 `ClientSession`보단 비동기 I/O에 수명이 종속적인 구조체이기 때문입니다.

그래서 `IOCPCore` 쪽에서 수명을 보장해주되,
해당 객체의 소멸은 `ClientSession`이 트리거합니다.
(직접 소멸시킨다는건 아닙니다.)

기본적으로,
`IOCPCore`에서는 `OVERLAPPEDEx` 객체들을 `shared_ptr`의 형태로 들고 있습니다.

그리고 종료 함수(`ClientSession::TryToClose()`)가 호출되면,
해당 클라이언트가 소유하고 있는 소켓에 대해 `shutdown()`이 호출되어서,
`IOCPCore::IoThread`가 처리하고 있는 I/O도 종료됩니다.

만약 그런 종료 상황이 발생하게 되면,
어떤 분기를 통하든 해당 소켓의 모든 I/O가 종료되기 때문에,
`OVERLAPPEDEx` 객체도 삭제해버려도 되게 됩니다.

`IOCPCore::IoThread`의 해당 I/O 예외 처리 절차에서 해당 I/O를 담당하는 `OVERLAPPEDEx`를 종료시킨다면,
`OVERLAPPEDEx` 객체의 수명이 비동기 I/O에 종속적이게 됩니다.

그리고, 만약 `WSARecv()` / `WSASend()`가 호출되어있지 않은 상황이라면
`ClientSession::TryToClose()`에서 `shutdown()`보다 먼저
해당 소켓에 `WSARecv()` / `WSASend()`를 호출해서 강제로 오류를 받게함으로써
해당 `OVERLAPPEDEx` 객체를 소멸시킬 수 있습니다.

> 요약하면,
> `OVERLAPPEDEx` 객체는 `IOCPCore`가 별도로 소유한다.
> `ClientSession::TryToClose()`가 트리거되었을 때,
> 해당 소켓에 대한 `shutdown()`을 호출하게 되어서
> `IOCPCore::IoThread()`의 오류 처리 절차에서 해제된다.
> 만약 `WSASend()` / `WSARecv()`가 호출되어있지 않아서 객체가 해제되지 않을 경우를 대비해서
> `TryToClose()`에서 별도로 해당 함수들을 한번 더 호출해준다.

## 두 번째 방법(폐기됨)

이 방법은 이렇게 요약할 수 있습니다.

1. `OVERLAPPEDEx` 객체는 각 `ClientSession`이 동적 할당으로 가지고 있는다.
2. `ClientSession` 내에 비동기 I/O 시 1 증가하고 비동기 I/O 완료 시 1 감소하는 `pending` 카운터를 둔다.
    - 정확히는 비동기 I/O 실행과 다음 실행을 이어서 실행할 때는 감소시키지 않고,
    비동기 I/O가 완전히 종료된 상황에서만 감소시키는 형태이다.
3. `ClientSession`에서 해당 객체 삭제를 트리거할 시, 먼저 새로운 비동기 I/O가 실행되는걸 막고,
`pending` 카운터가 0이 될 때 까지 기다린다.
   - `ClientSession`에 `closing` 변수를 두어 I/O 스레드가 해당 변수를 보고 비동기 I/O를 더이상 실행할 수 없도록 한다.
   - `pending` 카운터가 0이 될 때 까지 기다리는 과정은 CV로 처리한다.
4. `closing == true` / `pending == 0`이 된다면,
두 `OVERLAPPEDEx` 객체는 수동으로 메모리 해제된다.
이 과정에서 `OVERLAPPEDEx` 객체 내부의 `shared_ptr<ClientSession>`도 소멸된다.

여기서 중요한건,
`closing` 확인과 `pending` 증가, 감소 / `WSASend()` / `WSARecv()`를 같은 뮤텍스 범위 안에 놓아야 한다는 점입니다.

그렇지 않으면

1. I/O 스레드가 `closing == false` 확인
2. 종료시키려는 스레드가 `closing == true`로 바꾸고 현 시점에는 `pending == 0`이므로 `OVERLAPPEDEx` 객체 정리
3. I/O 스레드가 `pending++`하고 `OVERLAPPEDEx` 객체를 통해 비동기 I/O 함수 호출

이런 식으로 `OVERLAPPEDEx` 객체는 삭제되었는데 비동기 I/O 함수가 호출되는 일이 생길 수 있거나,

1. I/O 스레드가 `closing == false` 확인
2. I/O 스레드가 `pending++`함
3. 종료시키려는 스레드가 `closing == true`로 바꿈
4. 종료시키려는 스레드가 `CancelIoEx()`를 호출해서 현재 실행중인 비동기 I/O 작업 종료함
5. I/O 스레드가 `WSARecv()` 호출함
6. 종료시키려는 스레드는 `WSARecv()`가 종료되지 않아 영원히 `pending != 0`이 됨.

이렇게 `CancelIoEx()` 이후에 `WSARecv()`가 호출되어서 `WSARecv()`가 영원히 대기함으로써
`pending`이 영원히 `0`이 되지 않는 문제가 발생할 수 있습니다.

그리고 `IOCPCore`의 I/O 워커 스레드에서 종료해야하는 상황을 감지했을 경우에는
그 자리에서 `ClientSession::TryToClose()`를 호출하지 않고
`ThreadPool`에 해당 `ClientSession`에 대한 종료 `ITask`를 넘겨 처리합니다.

### 추가적인 고려사항

- `WSARecv()`는 영원히 대기할 수 있음. 그래서 `CancelIoEx()` 호출해야함.

그리고 이 구조의 경우 `pending` / `closing` / `WSASend()` / `WSARecv()`를 모두 `ClientSession::io_lifecycle_mutex`에 묶어야 하기 때문에
`ClientSession` 객체 내에서

- `closing` 검사
- `pending` 증감
- `WSASend()`
- `WSARecv()`

가 모두 진행되는 것이 올바르다고 판단해서,
`ClientSession` 내에 이런 함수들을 만듭니다.

- `bool FinishIoIfClosing()` : `closing`을 검사하고 `closing == true`라면 `--pending`하고 `true` 반환하는 함수
- `PostRecv(OVERLAPPEDEx*&)` : 말 그대로 송신 요청(`FinishIoIfClosing()` 함수가 내부에 있음)
- `PostSend(OVERLAPPEDEx*&)` : 말 그대로 수신 요청(`FinishIoIfClosing()` 함수가 내부에 있음.)

- 문제 : `pending`은 실행될 수 있는 비동기 I/O의 최대 갯수로, 비동기 I/O가 완전히 종료됐을 때만 감소되는데,
첫 `WSARecv()`는 그렇다 쳐도, 첫 `WSASend()`에서는 어떻게 처리하지? 매번 `pending++`을 하는 코드는 좀 그런데..
  - `WSARecv()`는 비동기 I/O가 완전히 종료됐을 때만 `pending`을 감소시키고, `WSASend()`는 매번 함수 호출마다 증감?
  - 그냥 매번 `pending`을 증감하자..

### 각 변수의 의미

- `io_pending_num`(`pending`)(`remain_io`)(이름이 계속 바뀜) : `OVERLAPPEDEx`를 아직 쓰고 있는 I/O 흐름의 수
(완료가 나와서 처리 중인 것도 포함.)
  - 흐름이 끝날 때만 감소
  - 감소시키는 시점은 그 `OVERLAPPEDEx`를 다 쓴 시점만
  (그렇게 하지 않으면`TryToClose()`가 `OVERLAPPEDEx`를 먼저 지우게 됨..)
- `closing` : 종료 상태, 더 이상 비동기 I/O가 걸릴 수 없음을 나타내는 플래그

### 구현에서 마주친 문제

1. `remain_io`를 입출력 완료마다 감소시키고, 입출력 시작마다 증가시키려 함.
2. 그래서, 따로 `GQCS()` 직후마다 `remain_io`를 감소시키는 함수를 만들고 `FinishIoIfClosing()` 함수에서는 그냥 `closing == true` && `pending == 0`이면 `notify()`를 하려 함.
3. 그러다가 `GQCS()` 직후마다 그렇게 하면 
스레드 풀 스레드에서 `TryToClose()` 함수에서 먼저 `remain_io == 0`을 감지해서 
`OVERLAPPEDEx` 객체가 지워져서 
I/O 스레드에서 `OVERLAPPEDEx` 객체를 세팅하는 부분에서 
댕글링 포인터로 ㅈ된다는 것을 깨달음
4. 그래서 `remain_io--`과 `FinishIoIfClosing()`을 묶어야 한다는 결론에 도달함.(`remain_io`를 내리는 건 그 `OVERLAPPEDEx` 객체를 다 쓴 뒤에 해야함..)
5. 결국 `remain_io`를 계속 유지하다 필요할 때 감소시키는 것으로 변경(원점회귀)함.
6. 그런데 `WSASend()`만 첫 번째 호출 때에만 `pending`을 올려야한다는 것을 깨달음

### 의사 코드

대충 의사 코드로 표현해보면,

```cpp
// 종료하려는 스레드(TryToClose() 함수)
bool expected = false;
bool desired = true;


std::unique_lock<std::mutex> lock(mtx);
if (!closing.compare_exchange_strong(expected, desired)) { // closing을 true로 바꿈
    return false;
}

CancelIoEx(sock, nullptr);

cv.wait(lock, [&] () { return pending == 0; });

lock.unlock();

delete ex_send;
delete ex_recv;


// I/O 스레드(일부)(ClientSession의 FinishIoIfClosing() / PostRecv() / PostSend() 참고)

// 비동기 I/O 완료 시
std::lock_guard<std::mutex> lock(mtx);
pending--;

// 다음 비동기 I/O 진행 시
std::lock_guard<std::mutex> lock(mtx);
if (closing.load() == true) {
    if (pending == 0) {
        cv.notify_all();
    }
    continue;
}

// 대충 WSASend()를 위한 준비(안 무거움)
pending++;
WSASend(); // WSARecv()도 해당됨.
```
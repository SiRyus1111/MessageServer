# ThreadPool 관련 설계

## ThreadPool 객체란?

`ThreadPool` 객체는 작업을 받아서 처리하는 스레드들이 모여있는 객체이다.

- `Thread`은 `ITasks` Task Queue를 소유한다.
- `ITasks`에 새 `ITask`가 `Push()`되면 한 스레드가 해당 작업을 `Pop()` 후 실행한다.
  - 이 과정은 CV를 통해 구현된다.
- 각 스레드들을 보관하는 `threads` vector를 소유한다.
- 스레드 풀의 종료 상태를 나타내는 `closing` 변수를 가지고 있다.

그리고, 현재는 ThreadPool 객체는 
수신 스레드의 패킷 핸들러가 생성한 **작업**의 처리만을 담당한다.
(패킷 처리는 수신 스레드의 패킷 핸들러가 담당한다.)

## ITask 객체들

`ThreadPool` 객체는 각 요청을 `ITask`의 형태로 받는다.

`ITask`에는 Command 패턴을 적용하여,
`ThreadPool`의 스레드는 오직 `Execute()` 함수만을 실행해도 되도록 한다.

각 `ITask` 객체에는

- `ITask`를 실행하는데 필요한 정보
  - 적용해야할 `ClientSession`
  - 전송할 바이트열
  - 등등..
- `Execute()` : `ITask`가 실행하는 동작

을 담는다.

[`Execute()`] 함수에는 어떤 매개변수도 넣지 않는다.

`ITask` 객체들은 각각 크기가 달라질 수 있기 때문에
직접적으로 큐에 넣지 않고,
`shared_ptr`를 이용해서 큐에서 동일한 크기로 다룰 수 있게 한다.

### ITask 객체들에서 ClientSession에 weak_ptr를 사용하는 이유

`ITask` 객체들은 작업에 따라 `ClientSession` 객체를 소유할 수 있는데,
소유하는 경우에는 무조건 `weak_ptr`를 사용해서 접근한다.

이유는,
해당 `ITask`가 해당 `ClientSession`의 생명 주기에 간섭하지 않고
`ClientSession`은 
오직 `Manager`의 `shared_ptr`와
`Client*Thread()` 스레드의 `shared_ptr`로 수명이 결정되어야 하기 때문이다.

## 패킷 처리 과정에서의 패킷 변환

수신한 패킷은,

```text
Packet -> ITask -> (ThreadPool::ITasks에 Push) -> (필요 시)Packet
```

이 순서로 변하게 됩니다.

각 변환 과정은

- `Packet -> ITask` : 수신 스레드의 패킷 핸들러
- `ITask -> Packet` : 스레드 풀(`ThreadPool::WorkerThread()`에서 `ITask::Execute()` 실행의 과정으로)

이렇게 됩니다.

## 스레드 풀의 종료 절차

> 스레드 풀은 현재는 남은 `ITask`가 있어도 그대로 종료하는 모델을 생각 중입니다.

`ThreadPool` 객체의 별도의 `CloseThreadPool()` 함수에서 종료 절차를 수행하게 된다.

종료 절차는,

1. `closing`을 `true`로 변환(뮤텍스를 잡고 해당 동작을 수행함, 조건을 바꾸므로..)
2. `cv.notify_all()`을 통해 모든 스레드를 깨움
3. 각 스레드가 종료되었는지 `threads`의 각 `std::thread`객체에 `join()` 함수를 호출함

이렇게 된다.

여기서, 무조건 `closing`을 먼저 `true`로 변환해야
`cv.notify_all()` 시점에 다른 스레드들이 해당 변수의 변화를 인식할 수 있다.
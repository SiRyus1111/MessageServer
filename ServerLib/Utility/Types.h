// 다른 헤더와 이 헤더를 순환 참조 할 때는 무조건 이 헤더가 상위에 있어야 함.
// 즉, 순환 참조를 풀기 위해 이 헤더를 .cpp 파일로 분할하면 안됨.
// (헤더 우선순위 정렬을 위함)
#pragma once

#include <iostream>
#include <cstdint>
#include <memory>

using SessionID = uint64_t;

const uint32_t MAX_NICKNAME_LENGTH = 32;
const SessionID INITIAL_SESSION_ID = 0;
const uint16_t SERVER_PORT = 9000;
const uint32_t MAX_PAYLOAD_LENGTH = 1024;

// IOCP / OVERLAPPEDEx / SR_check 용 상수들
constexpr uint32_t SEND = 1;
constexpr uint32_t RECV = 3;

const size_t POOL_THREAD_NUM = 8;

struct Packet;

struct NetState {
    // 진행
    bool header_recv = false;
    bool payload_recv = false;
    bool header_send = false;
    bool payload_send = false;

    // 예외
    bool transport_error = false;
    bool peer_closed = false;
    bool protocol_error = false;

    bool IsExceptionOccured() {
        return transport_error || peer_closed || protocol_error;
    }
};
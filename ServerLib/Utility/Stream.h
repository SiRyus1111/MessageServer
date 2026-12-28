#pragma once

// 스트림

// 1. 버퍼를 입력받는다.
// 2. 버퍼에 순서대로 값을 쓰거나 읽을 수 있다.

// 이게 스트림 클래스!

// 장점은, 프로토콜의 페이로드를 여러 구역으로 나눠서 저장해야할 때
// 단순한 memcpy()보다 편리하고 버그가 생길 걱정이 적어진다.

// 내 프로젝트의 패킷 헤더는 어차피 생성자에서 원소들을 입력받으니 걱정할 필요는 없다.
// 현재 IOCP 서버에도 이 객체를 적용할 수 있을 것 같다..
// 패킷 파싱할 떄?
// ClientSession::GeneratePacket() / ClientSession::HandlePacket() 함수에서 쓰면 되겠네.

// 아, 그리고 이건 링 버퍼같은게 아니다.

// 그리고 이건 지정된 버퍼에 대해 차례대로 읽기 / 지정된 버퍼에 대해 차례대로 쓰기만 가능하다.
// 어디서부터 읽고 쓸지 지정 못함.

#include <vector>
#include <cstddef>
#include <cstring>

class Stream {
private:
    std::vector<std::byte> buffer;
    size_t offset;
public:
    Stream() : offset(0) {

    }

    void SetBuffer(std::vector<std::byte>& _buffer) {
        buffer = _buffer;
        offset = 0;

        return;
    }

    bool Write(const char* data, size_t data_size) {
        if (buffer.size() < offset + data_size) {
            return false;
        }

        memcpy(buffer.data() + offset, data, data_size);

        offset += data_size;

        return true;
    }

    bool Read(char* data, size_t data_size) {
        if (buffer.size() < offset + data_size) {
            return false;
        }

        memcpy(data, buffer.data() + offset, data_size);

        offset += data_size;

        return true;
    }
};
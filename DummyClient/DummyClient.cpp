#include <iostream>
#include <Winsock2.h>
#include <WS2tcpip.h>
#include <string>
#include <limits>

#include "Packet/Packet.h"
#include "TestScenarios.h"

int main()
{
    int mode;
    std::cout << "mode : ";
    std::cin >> mode;
    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');

    switch (mode)
    {
    case 1:
        RunInteractive();
        break;

    case 2:
        RunMessageTest();
        break;

    case 3:
        RunMultiMessageTest();
        break;
    case 4:
        RunSimpleConnectionTest();
        break;
    }
}
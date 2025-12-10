#include "include/conn.h"
#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <unistd.h>
#include <sys/types.h>
#include <csignal>

#ifdef CLIENT_USE_mq
#include "connmq.h"
#elif defined(CLIENT_USE_fifo)
#include "connfifo.h"
#elif defined(CLIENT_USE_sock)
#include "connsock.h"
#endif

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Использование: " << argv[0] << " <host_pid> <n_goats> <mq|fifo|sock>" << std::endl;
        return 1;
    }

    pid_t host_pid = std::stoi(argv[1]);
    int n_goats = std::stoi(argv[2]);
    std::string conn_type = argv[3];

    if (n_goats <= 0) {
        std::cerr << "Количество козлят должно быть положительным" << std::endl;
        return 1;
    }

    srand(time(nullptr) ^ getpid());

    std::cout << "=== КЛИЕНТ (КОЗЛЯТА) ===" << std::endl;
    std::cout << "PID хоста: " << host_pid << std::endl;
    std::cout << "Количество козлят: " << n_goats << std::endl;
    std::cout << "Тип соединения: " << conn_type << std::endl;

    // Отправляем сигнал хосту
    std::cout << "Отправляю сигнал хосту..." << std::endl;
    if (kill(host_pid, SIGUSR1) == -1) {
        std::cerr << "Ошибка отправки сигнала" << std::endl;
        return 1;
    }

    std::cout << "Жду пока хост создаст очередь..." << std::endl;
    sleep(1);

    Conn* conn = nullptr;
    try {
        #ifdef CLIENT_USE_mq
        if (conn_type == "mq") {
            std::cout << "DEBUG: Creating ConnMQ object" << std::endl;
            conn = new ConnMQ(std::to_string(host_pid), false);
            std::cout << "DEBUG: ConnMQ object created at " << conn << std::endl;
        } else {
            throw std::runtime_error("This build supports only mq");
        }
        #elif defined(CLIENT_USE_fifo)
        if (conn_type == "fifo") {
            conn = new ConnFifo(std::to_string(host_pid), false);
        } else {
            throw std::runtime_error("This build supports only fifo");
        }
        #elif defined(CLIENT_USE_sock)
        if (conn_type == "sock") {
            conn = new ConnSock(std::to_string(host_pid), false);
        } else {
            throw std::runtime_error("This build supports only sock");
        }
        #endif
    } catch (const std::exception& e) {
        std::cerr << "Ошибка подключения: " << e.what() << std::endl;
        return 1;
    }

    // состояния козлят
    std::vector<bool> goats_alive(n_goats, true);
    std::vector<int> goat_numbers(n_goats);
    std::vector<int> statuses(n_goats);

    while (true) {
        for (int i = 0; i < n_goats; ++i) {
            if (goats_alive[i]) {
                // Живой козленок: 1-100
                goat_numbers[i] = rand() % 100 + 1;
            } else {
                // Мертвый козленок: 1-50
                goat_numbers[i] = rand() % 50 + 1;
            }
        }

        if (!conn->write(goat_numbers.data(), n_goats * sizeof(int))) {
            std::cerr << "Ошибка отправки данных хосту" << std::endl;
            break;
        }
        sleep(3);
        if (!conn->read(statuses.data(), n_goats * sizeof(int))) {
            std::cerr << "Ошибка получения статусов от хоста" << std::endl;
            break;
        }

        // Проверяем сигнал завершения
        bool should_terminate = true;
        for (int i = 0; i < n_goats; ++i) {
            if (statuses[i] != -1) {
                should_terminate = false;
                break;
            }
        }

        if (should_terminate) {
            std::cout << "Хост завершил игру" << std::endl;
            break;
        }

        for (int i = 0; i < n_goats; ++i) {
            goats_alive[i] = (statuses[i] == 1);
        }

        std::cout << "\nСостояние козлят: ";
        for (int i = 0; i < n_goats; ++i) {
            std::cout << (goats_alive[i] ? "Ж" : "М") << " ";
        }
        std::cout << std::endl;

        bool all_dead = true;
        for (bool alive : goats_alive) {
            if (alive) {
                all_dead = false;
                break;
            }
        }

        if (all_dead) {
            std::cout << "Все козлята мертвы!" << std::endl;
        }
    }

    delete conn;
    return 0;
}
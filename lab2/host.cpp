#include "include/conn.h"
#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <csignal>
#include <unistd.h>
#include <poll.h>
#include <thread>
#include <chrono>
#include <algorithm>

#ifdef USE_mq
#include "connmq.h"
#elif defined(USE_fifo)
#include "connfifo.h"
#elif defined(USE_sock)
#include "connsock.h"
#endif

volatile sig_atomic_t got_signal = 0;

void signal_handler(int /*sig*/) {
    got_signal = 1;
}

int get_wolf_number(int timeout_sec) {
    struct pollfd fds;
    fds.fd = 0; // stdin
    fds.events = POLLIN;

    std::cout << "\nВведите число волка (1-100) или ждите " << timeout_sec << " сек для случайного: ";
    std::cout.flush();

    int result = poll(&fds, 1, timeout_sec * 1000);

    if (result > 0 && (fds.revents & POLLIN)) {
        int number;
        std::cin >> number;
        if (number < 1 || number > 100) {
            std::cout << "Некорректное число. Генерирую случайное." << std::endl;
            number = rand() % 100 + 1;
        }
        return number;
    } else {
        int number = rand() % 100 + 1;
        std::cout << "Случайное число: " << number << std::endl;
        return number;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Использование: " << argv[0] << " <n_goats> <mq|fifo|sock>" << std::endl;
        return 1;
    }

    int n_goats = std::stoi(argv[1]);
    std::string conn_type = argv[2];

    if (n_goats <= 0) {
        std::cerr << "Количество козлят должно быть положительным" << std::endl;
        return 1;
    }

    srand(time(nullptr));

    // Установка обработчика сигнала
    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR1, &sa, NULL);

    std::cout << "=== ХОСТ (ВОЛК) ===" << std::endl;
    std::cout << "PID: " << getpid() << std::endl;
    std::cout << "Количество козлят: " << n_goats << std::endl;
    std::cout << "Тип соединения: " << conn_type << std::endl;
    std::cout << "Ожидание сигнала SIGUSR1 от клиента..." << std::endl;

    // Ждем сигнала от клиента
    while (!got_signal) {
        pause();
    }

    std::cout << "Получен сигнал от клиента. Создаю соединение..." << std::endl;


    Conn* conn = nullptr;
    try {
        #ifdef USE_mq
        if (conn_type == "mq") {
            std::cout << "DEBUG: Creating ConnMQ HOST" << std::endl;
            conn = new ConnMQ(std::to_string(getpid()), true);
            std::cout << "DEBUG: Created ConnMQ HOST" << std::endl;
        } else {
            throw std::runtime_error("This build supports only mq");
        }
        #elif defined(USE_fifo)
        if (conn_type == "fifo") {
            conn = new ConnFifo(std::to_string(getpid()), true);
        } else {
            throw std::runtime_error("This build supports only fifo");
        }
        #elif defined(USE_sock)
        if (conn_type == "sock") {
            conn = new ConnSock(std::to_string(getpid()), true);
        } else {
            throw std::runtime_error("This build supports only sock");
        }
        #endif

        if (!conn->waitForConnection()) {
            std::cerr << "Ошибка при ожидании подключения" << std::endl;
            delete conn;
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Ошибка создания соединения: " << e.what() << std::endl;
        return 1;
    }

    std::vector<bool> goats_alive(n_goats, true);
    std::vector<int> goat_values(n_goats);
    int consecutive_all_dead = 0;
    int round = 1;

    while (consecutive_all_dead < 2) {
        std::cout << "\n=== Раунд " << round << " ===" << std::endl;

        int wolf_number = get_wolf_number(3);
        std::cout << "Число волка: " << wolf_number << std::endl;

        if (!conn->read(goat_values.data(), n_goats * sizeof(int))) {
            std::cerr << "Ошибка чтения от клиента" << std::endl;
            break;
        }

        // Обработка раунда
        int hidden = 0, caught = 0, dead_before = 0, dead_after = 0;
        std::vector<int> statuses(n_goats);

        for (int i = 0; i < n_goats; ++i) {
            int diff = abs(wolf_number - goat_values[i]);

            if (goats_alive[i]) {
                // Живой козленок
                if (diff <= 70 / n_goats) {
                    // Спрятался
                    statuses[i] = 1; // остался жив
                    hidden++;
                } else {
                    // Попался
                    statuses[i] = 0; // стал мертвым
                    caught++;
                    goats_alive[i] = false;
                }
            } else {
                // Мертвый козленок
                dead_before++;
                if (diff <= 20 / n_goats) {
                    // Воскрес
                    statuses[i] = 1;
                    goats_alive[i] = true;
                } else {
                    statuses[i] = 0;
                    dead_after++;
                }
            }
        }

        if (!conn->write(statuses.data(), n_goats * sizeof(int))) {
            std::cerr << "Ошибка записи клиенту" << std::endl;
            break;
        }

        std::cout << "\nРезультаты раунда:" << std::endl;
        std::cout << "Числа козлят: ";
        for (int i = 0; i < n_goats; ++i) {
            std::cout << goat_values[i] << "(" << (goats_alive[i] ? "Ж" : "М") << ") ";
        }
        std::cout << "\nСпрятались: " << hidden << std::endl;
        std::cout << "Попались: " << caught << std::endl;
        std::cout << "Мертвых: " << dead_after << std::endl;

        bool all_dead = std::all_of(goats_alive.begin(), goats_alive.end(),
                                    [](bool alive) { return !alive; });
        if (all_dead) {
            consecutive_all_dead++;
            std::cout << "Все козлята мертвы! (" << consecutive_all_dead << "/2)" << std::endl;
        } else {
            consecutive_all_dead = 0;
        }

        round++;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    std::cout << "\n=== ИГРА ОКОНЧЕНА ===" << std::endl;
    std::cout << "Два раунда подряд все козлята мертвы" << std::endl;
    std::vector<int> terminate_signal(n_goats, -1);  // -1 как сигнал завершения
    conn->write(terminate_signal.data(), n_goats * sizeof(int));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    delete conn;
    return 0;
}

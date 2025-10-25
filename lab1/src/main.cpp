#include "daemon.h"

int main() {
    return Daemon::instance().run();
}

#include <cstdlib>
#include <string>
#include "Service.cpp"

int main(int ac, char **av) {
    if (ac == 1) {
        if (Service::runAsService(av) == EXIT_SUCCESS)
            return EXIT_SUCCESS;
        return Service::printUsage(av[0]);
    }

    // No verbs provided, so run as a service.

    return Service::printUsage(av[0]);
}

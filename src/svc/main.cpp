#include <cstdlib>
#include "Service.cpp"


int main(int ac, char **av) {
    if (ac == 2) {
        if (Service::runAsService(av) == EXIT_SUCCESS)
            return EXIT_SUCCESS;
        return Service::printUsage(av[0]);
    }

    // No verbs provided, so run as a service.
    SERVICE_TABLE_ENTRYW table[] = {
        { (LPWSTR) SVC_NAME, (LPSERVICE_MAIN_FUNCTIONW) Service::SvcMain },
        { NULL, NULL }
    };

    if (!StartServiceCtrlDispatcherW(table)) {
        Service::printUsage(av[0]);
        return 1;
    }

    return Service::printUsage(av[0]);
}
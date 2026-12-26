SVC_NAME = svc.exe
SVC_SOURCES = $(wildcard src/svc/*.cpp)
SVC_OBJECTS = $(SVC_SOURCES:.cpp=.obj)

WINKEY_NAME = winkey.exe
WINKEY_SOURCES = $(wildcard src/winkey/*.cpp)
WINKEY_OBJECTS = $(WINKEY_SOURCES:.cpp=.obj)

SHOW_CONSOLE = false

all: $(SVC_NAME) $(WINKEY_NAME)

%.obj: %.cpp
	cl /c /nologo /EHsc /Wall /WX /external:anglebrackets /external:W0 /wd4710 /Wv:18 /DSECURITY_WIN32 /Fo$@ /Tp$< /D"SHOW_CONSOLE=$(SHOW_CONSOLE)" /DUNICODE /D_UNICODE

$(SVC_NAME): $(SVC_OBJECTS)
	link /nologo /out:$(SVC_NAME) $(SVC_OBJECTS)

$(WINKEY_NAME): $(WINKEY_OBJECTS)
	link /nologo /out:$(WINKEY_NAME) user32.lib $(WINKEY_OBJECTS)

install:
	$(SVC_NAME) install

start:
	$(SVC_NAME) start

stop:
	$(SVC_NAME) stop

delete:
	$(SVC_NAME) delete

query:
	powershell -c "sc.exe queryex type=service state=all | Select-String \"SERVICE_NAME: tinky\" -Context 0,3"
	powershell -c "tasklist | Select-String winkey"

clean:
	-del $(subst /,\,$(SVC_OBJECTS) $(WINKEY_OBJECTS)) 2>nul

fclean: clean
	-del $(SVC_NAME) $(WINKEY_NAME) 2>nul

re: fclean all

.PHONY: all clean fclean re install start stop delete query

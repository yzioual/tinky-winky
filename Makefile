CC      = cl
CFLAGS  = /nologo /Wall /WX
LINK    = link
LFLAGS  = /nologo
LIBS    = user32.lib

all: hello.exe greet.exe

hello.exe: hello.obj
	$(LINK) $(LFLAGS) /OUT:$@ $**

greet.exe: greet.obj
	$(LINK) $(LFLAGS) /OUT:$@ $** $(LIBS)

.c.obj:
	$(CC) $(CFLAGS) /c $<

clean:
	-del *.obj *.exe 2>nul

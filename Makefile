CC = gcc
CFLAGS = -Wall -municode
LIBS = -lcomctl32 -lgdi32 -luser32

SRC_CORE = core/automation.c core/mouseActions.c core/typeText.c
SRC_GUI = gui/main.c

all:
	$(CC) $(SRC_CORE) $(SRC_GUI) -o AutomationTool.exe $(CFLAGS) $(LIBS)

clean:
	del /Q *.exe *.o *.log *.txt 2>nul

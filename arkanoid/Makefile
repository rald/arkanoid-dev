.PHONY: clean

arkanoid.exe: main.c
	gcc main.c -o arkanoid.exe \
	-I ../../SDL2/include/SDL2 \
	-L ../../SDL2/bin -L ../../SDL2/lib \
	-lmingw32 -lSDL2main -lSDL2 -mwindows

clean:
	rm arkanoid.exe

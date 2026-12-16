LIBS = sdl12_compat SDL_image

pixeltest: pixeltest.c ../../libcrtxy/libcrtxy.a
	$(CC) -std=c23 -Wall -Wextra -I ../../libcrtxy $< -L ../../libcrtxy -l:libcrtxy.a $(shell pkg-config --cflags --libs $(LIBS)) -lm -o $@

.PHONY: check clean
check: pixeltest
	./pixeltest

clean:
	$(RM) pixeltest

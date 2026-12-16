LIBS = sdl12_compat SDL_image

linetest: linetest.c ../../libcrtxy/libcrtxy.a
	$(CC) -std=c23 -Wall -Wextra -I ../../libcrtxy $< -L ../../libcrtxy -l:libcrtxy.a $(shell pkg-config --cflags --libs $(LIBS)) -lm -o $@

.PHONY: check run clean
check: linetest
	./linetest --check

run: linetest
	./linetest

clean:
	$(RM) linetest

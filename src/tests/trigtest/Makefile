LIBS = sdl12_compat SDL_image

trigtest: trigtest.c ../../libcrtxy/libcrtxy.a
	$(CC) -std=c23 -Wall -Wextra -I ../../libcrtxy $< -L ../../libcrtxy -l:libcrtxy.a $(shell pkg-config --cflags --libs $(LIBS)) -lm -o $@

.PHONY: check run clean
check: trigtest
	./trigtest --check

run: trigtest
	./trigtest

clean:
	$(RM) trigtest

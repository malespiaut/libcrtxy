LIBS = sdl12_compat SDL_image

trigtest: trigtest.c ../../libcrtxy/libcrtxy.a
	$(CC) -Wall -Wextra -I ../../libcrtxy $< -L ../../libcrtxy -l:libcrtxy.a $(shell pkg-config --cflags --libs $(LIBS)) -lm -o $@

.PHONY: check clean
check: trigtest
	./trigtest

clean:
	$(RM) trigtest

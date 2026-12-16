LIBS = sdl12_compat SDL_image

scaletest: scaletest.c ../../libcrtxy/libcrtxy.a
	$(CC) -std=c23 -Wall -Wextra -I ../../libcrtxy $< -L ../../libcrtxy -l:libcrtxy.a $(shell pkg-config --cflags --libs $(LIBS)) -lm -o $@

.PHONY: check clean
check: scaletest
	./scaletest

clean:
	$(RM) scaletest

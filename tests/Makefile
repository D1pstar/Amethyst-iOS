CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -Werror -std=c11 -O0 -g

TESTS   = test_egl_bridge test_authenticator test_makefile_config
SRCDIR  = .

.PHONY: all clean check

all: $(TESTS)

test_egl_bridge: $(SRCDIR)/test_egl_bridge.c
	$(CC) $(CFLAGS) -o $@ $<

test_authenticator: $(SRCDIR)/test_authenticator.c
	$(CC) $(CFLAGS) -o $@ $<

test_makefile_config: $(SRCDIR)/test_makefile_config.c
	$(CC) $(CFLAGS) -o $@ $<

check: $(TESTS)
	@failed=0; \
	for t in $(TESTS); do \
		echo ""; \
		echo ">>> Running $$t"; \
		if [ "$$t" = "test_makefile_config" ]; then \
			./$$t ../Makefile || failed=1; \
		else \
			./$$t || failed=1; \
		fi; \
	done; \
	echo ""; \
	if [ $$failed -eq 0 ]; then \
		echo "All test suites passed."; \
	else \
		echo "SOME TEST SUITES FAILED."; \
		exit 1; \
	fi

clean:
	rm -f $(TESTS)

# Atkinson's theory of practical reasoning in Doxa.
# Requires the Doxa compiler (../doxac): cd ../doxac && make
DOXAC ?= ../doxac/build/doxac
RUNTIME = $(wildcard ../doxac/build/libdoxart.a) # linked into every program
PROGRAMS = diet pierson trains objections

.PHONY: all test clean
all: $(PROGRAMS:%=build/%)

build/%: %.doxa atkinson.doxa ../doxac/lib/agents.doxa ../doxac/lib/lists.doxa $(DOXAC) $(RUNTIME)
	@mkdir -p build
	$(DOXAC) $< -o $@

test: all
	@pass=0; fail=0; \
	for p in $(PROGRAMS); do \
	  ./build/$$p > build/$$p.out 2>&1; \
	  if diff -u expected/$$p.out build/$$p.out > build/$$p.diff; then \
	    echo "ok    $$p"; pass=$$((pass+1)); \
	  else echo "FAIL  $$p"; cat build/$$p.diff; fail=$$((fail+1)); fi; \
	done; echo "$$pass passed, $$fail failed"; [ $$fail = 0 ]

clean:
	rm -rf build

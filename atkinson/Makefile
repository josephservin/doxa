# Atkinson's theory of practical reasoning in Edoxa.
# Requires the Edoxa compiler (../edoxac): cd ../edoxac && make
EDOXAC ?= ../edoxac/build/edoxac
RUNTIME = $(wildcard ../edoxac/build/libedoxart.a) # linked into every program
PROGRAMS = diet pierson trains objections

.PHONY: all test clean
all: $(PROGRAMS:%=build/%)

build/%: %.edoxa atkinson.edoxa ../edoxac/lib/agents.edoxa ../edoxac/lib/lists.edoxa $(EDOXAC) $(RUNTIME)
	@mkdir -p build
	$(EDOXAC) $< -o $@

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

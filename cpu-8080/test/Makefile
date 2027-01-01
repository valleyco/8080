# SHELL=/bin/bash
.PHONY: all clean re

all: test

test: $(CPULIB) venv
	bash -c 'source .venv/bin/activate && python ./test.py $(CPULIB)'
	touch test

venv:
	python3 -m venv .venv
	bash -c 'source .venv/bin/activate && pip install -r requirements.txt'
	touch venv

clean:
	rm -fr .venv test venv

re:
	$(MAKE) clean
	$(MAKE) all

all: test

clean:
	rm -rf failures

test:
	@rm -f failures/*
	@echo Running tests:
	./RunTests.sh --handler=/q3 --reactor-config=cnf/reactor.conf --timeout 300 --num-threads 1
	@echo Shutdown while the data is still being scanned:
	./RunTests.sh --handler=/q3 --reactor-config=cnf/reactor.conf --timeout 300 --num-threads 1 --filter basic_

.PHONY: all clean test

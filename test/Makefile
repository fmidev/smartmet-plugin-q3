all: test

clean:
	rm -rf failures

test:
	@rm -f failures/*
	@mkdir -p failures
	@echo Running tests:
	./RunTests.sh --handler=/q3 --reactor-config=cnf/reactor.conf --timeout 300 --num-threads 1 ||\
		echo "Tests part 1 failed" >> failures/failures.log
	@echo Shutdown while the data is still being scanned:
	./RunTests.sh --handler=/q3 --reactor-config=cnf/reactor.conf --timeout 300 --num-threads 1 --filter basic_ ||\
		echo "Tests part 2 failed" >> failures/failures.log
	@if [ -f failures/failures.log ]; then \
		echo "Some tests failed. See failures/failures.log for details."; \
		false; \
	else \
		echo "All tests passed."; \
		true; \
	fi

.PHONY: all clean test

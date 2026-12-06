.PHONY: test avr esp32c3 clean

test:
	bash scripts/run_tests.sh

avr:
	bash scripts/build_avr.sh

esp32c3:
	bash scripts/build_esp32c3.sh

clean:
	rm -rf /tmp/a3drlib_test_bin
	find . -name '*.o' -delete
	find . -name '*.elf' -delete

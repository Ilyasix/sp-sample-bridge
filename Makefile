DIAG ?= 0
HZ ?= 1000
REV ?= $(shell git rev-parse --short=12 HEAD)
IMAGE ?= samplebridge-build:c031

.PHONY: image build clean

image:
	docker build -t $(IMAGE) docker

build: image
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace \
		--user "$(shell id -u):$(shell id -g)" $(IMAGE) \
		make -C firmware all REV=$(REV) HZ=$(HZ) DIAG=$(DIAG)

clean:
	$(MAKE) -C firmware clean

.PHONY: test flash monitor
test:
	python3 tests/check.py
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	$(CC) -std=c11 -Wall -Wextra -Werror -Ifirmware/Devices -Ifirmware/App tests/inputs.c firmware/Devices/motion.c firmware/App/controls.c -o "$$tmp/inputs"; "$$tmp/inputs"

flash: build
	@echo "Wokwi: Start Simulator — wokwi.toml, firmware/build/firmware.hex"

monitor:
	@python3 -c 'import socket,sys; s=socket.create_connection(("127.0.0.1",47731)); [print(line.decode(errors="replace"),end="",flush=True) for line in s.makefile("rb")]'

.PHONY: protocol
test: protocol
protocol:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	$(CC) -std=c11 -Wall -Wextra -Werror -Ifirmware/App tests/window.c firmware/App/window.c firmware/App/journal.c -o "$$tmp/window"; "$$tmp/window"

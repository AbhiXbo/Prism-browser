# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Root build and verification targets for Prism Browser

PYTHON ?= python3

.PHONY: all engine daemon test-daemon test-cpp sbom check clean

all: engine daemon

engine:
	$(MAKE) -C engine/ffi all

daemon:
	$(MAKE) -C daemon all

test-daemon:
	$(MAKE) -C daemon test

test-cpp:
	$(MAKE) -C daemon/tests test

sbom:
	$(PYTHON) tools/generate_sbom.py --out docs/SBOM_V010.json

check:
	$(PYTHON) tools/run_all_checks.py

clean:
	$(MAKE) -C engine/ffi clean
	$(MAKE) -C daemon clean

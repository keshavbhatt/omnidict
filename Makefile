# Top-level entry points. The pipeline has its own Makefile (pipeline/), the
# app builds through scripts/dev-build.sh against the KDE snap SDK.
#
#   make fixture   build the sample bundle the C++ tests read
#   make build     configure and build the app with tests, warnings as errors
#   make test      pipeline tests, fixture, app build, ctest
#   make lint      ruff, mypy, clang-format, clang-tidy, shellcheck, reuse
#   make format    apply ruff format and clang-format

export PATH := $(HOME)/.local/bin:$(PATH)

BUILD_DIR ?= build
# app/src/modules holds subtrees with their own style (KtechpitApps), checked in their repositories.
CXX_SOURCES := $(shell find app/src app/tests -path app/src/modules -prune -o \( -name '*.cpp' -o -name '*.h' \) -print)
# *_windows.cpp builds on Windows only, so the Linux compile database does not list it.
# services/licensing builds only with OMNIDICT_LICENSING (the Microsoft Store build, ADR-024).
TIDY_SOURCES := $(shell find app/src app/tests \( -path app/src/modules -o -path app/src/services/licensing \) -prune -o -name '*.cpp' ! -name '*_windows.cpp' -print)

.PHONY: all fixture build test test-pipeline test-app lint lint-pipeline lint-app format clean distclean

all: test

fixture:
	$(MAKE) -C pipeline fixture

build:
	OMNIDICT_BUILD_DIR=$(abspath $(BUILD_DIR)) \
	OMNIDICT_CMAKE_ARGS="-DOMNIDICT_BUILD_TESTS=ON -DOMNIDICT_WERROR=ON" \
	scripts/dev-build.sh

test-pipeline:
	$(MAKE) -C pipeline test

test-app: fixture build
	OMNIDICT_BUILD_DIR=$(abspath $(BUILD_DIR)) scripts/dev-run.sh --ctest

test: test-pipeline test-app

lint-pipeline:
	$(MAKE) -C pipeline lint

lint-app: build
	clang-format --dry-run --Werror $(CXX_SOURCES)
	clang-tidy -p $(BUILD_DIR) --quiet --warnings-as-errors='*' $(TIDY_SOURCES)
	shellcheck -x scripts/*.sh

# reuse 6 scans git-ignored trees such as pipeline/.venv, so lint what git
# tracks plus new files; CI runs the full `reuse lint` on a clean checkout.
lint: lint-pipeline lint-app
	# A link that points out of the repository (ktechpit-style has one) is not a file to check.
	git ls-files --cached --others --exclude-standard -z | xargs -0 sh -c 'for f; do [ -L "$$f" ] || [ ! -e "$$f" ] || printf "%s\0" "$$f"; done' _ | xargs -0 reuse lint-file

format:
	$(MAKE) -C pipeline format
	clang-format -i $(CXX_SOURCES)

clean:
	rm -rf $(BUILD_DIR) compile_commands.json
	$(MAKE) -C pipeline clean

# Everything generated, for a small copy of the repository: `make test` brings it back.
distclean: clean
	$(MAKE) -C pipeline distclean

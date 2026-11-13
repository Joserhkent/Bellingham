.PHONY: all run clean

all:
	@cmake --build build -j$$(nproc)

run:
	@./run.sh

clean:
	@rm -rf build

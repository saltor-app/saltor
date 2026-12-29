.PHONY: all model library test app
all: app

model:
	@printf '%s  %s\n' 'dcfe1bfebc4b654ede8188150f43af25e224ef3bc47b1fa5210126172c8fcf2e' 'Segmenter/model.bin' | shasum -a 256 -c -

library: model
	cargo build --manifest-path Segmenter/Cargo.toml --target-dir Segmenter/target --locked --release

test: library
	cargo test --manifest-path Segmenter/Cargo.toml --target-dir Segmenter/target --locked
	swift test -j 4

app: library
	bash Scripts/build-app.sh

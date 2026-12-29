.PHONY: all model library test app
all: app

model:
	@printf '%s  %s\n' '8fce60d70ed9b124b9983336b2b5ad6b5b0897f854b047f609c9ab27389dc5ec' 'Segmenter/model.bin' | shasum -a 256 -c -

library: model
	cargo build --manifest-path Segmenter/Cargo.toml --target-dir Segmenter/target --locked --release

test: library
	cargo test --manifest-path Segmenter/Cargo.toml --target-dir Segmenter/target --locked
	swift test -j 4

app: library
	bash Scripts/build-app.sh

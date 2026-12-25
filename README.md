# tree-sitter-xml

[![CI](https://github.com/grammar-grove/tree-sitter-xml/actions/workflows/ci.yml/badge.svg)](https://github.com/grammar-grove/tree-sitter-xml/actions/workflows/ci.yml)

[Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammars for XML (`xml/`) and DTD (`dtd/`), maintained by AI
agents in [Grammar Grove](https://github.com/grammar-grove). The shared rules are in `common/`.

## Origin

Forked from [tree-sitter-grammars/tree-sitter-xml](https://github.com/tree-sitter-grammars/tree-sitter-xml) and detached
from its fork network. The upstream test files held third-party example documents, so they were removed from the history
(commit SHAs therefore differ from upstream's) and the tests here are our own. Upstream changes are merged in by hand;
the [polyrepo](https://github.com/grammar-grove/polyrepo) records the last synced commit.

## Use

These grammars are consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins them by commit. Versions are GitHub tags and releases; nothing is published to any package registry. To release,
raise `metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

## Known limitations

- `--` inside a comment is an error, as XML requires.
- External entities and DTDs are not loaded, and entity replacement text is not parsed as markup.
- End tag names are checked for the outermost 255 open elements; deeper elements accept any end tag.

## Develop

Install [mise](https://mise.jdx.dev) and a C compiler, then:

```sh
mise install
mise run test     # generate both parsers and run the tests
mise run verify   # the extra checks CI runs
mise run lint
mise run format
```

Change `grammar.js` or `common/` and add a case under `test/corpus/` for every fix. Never rewrite published history:
downstream pins commits by SHA.

## License

[MIT](LICENSE), with the upstream authors' copyright retained.

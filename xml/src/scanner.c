#define TS_XML
#include "../../common/scanner.h"
#include "tree_sitter/array.h"

#include <string.h>

/// The hashes of the open tag names that fit in the serialization buffer, after the overflow counter
#define MAX_TAGS ((TREE_SITTER_SERIALIZATION_BUFFER_SIZE - sizeof(uint32_t)) / sizeof(uint32_t))

typedef struct {
    Array(uint32_t) tags;
    // Open elements nested deeper than MAX_TAGS: their names are not kept, so any end tag closes them. ~keep
    uint32_t overflow;
} Scanner;

/// Consume a name and return the FNV-1a hash of its code points in *hash
static bool scan_tag_name(TSLexer *lexer, uint32_t *hash) {
    if (!is_valid_name_start_char(lexer->lookahead))
        return false;

    *hash = 2166136261U;
    while (is_valid_name_char(lexer->lookahead)) {
        *hash = (*hash ^ (uint32_t)lexer->lookahead) * 16777619U;
        advance(lexer);
    }
    return true;
}

static bool scan_start_tag_name(Scanner *scanner, TSLexer *lexer) {
    uint32_t hash = 0;
    if (!scan_tag_name(lexer, &hash))
        return false;

    if (scanner->tags.size < MAX_TAGS) {
        array_push(&scanner->tags, hash);
    } else {
        scanner->overflow++;
    }
    lexer->result_symbol = START_TAG_NAME;
    return true;
}

static void pop_tag(Scanner *scanner) {
    if (scanner->overflow > 0) {
        scanner->overflow--;
    } else if (scanner->tags.size > 0) {
        (void)array_pop(&scanner->tags);
    }
}

static bool scan_end_tag_name(Scanner *scanner, TSLexer *lexer) {
    uint32_t hash = 0;
    if (!scan_tag_name(lexer, &hash))
        return false;

    if (scanner->overflow == 0 && (scanner->tags.size == 0 || *array_back(&scanner->tags) != hash))
        return false;

    pop_tag(scanner);
    lexer->result_symbol = END_TAG_NAME;
    return true;
}

static bool scan_self_closing_tag_delimiter(Scanner *scanner, TSLexer *lexer) {
    advance(lexer);
    advance_if_eq(lexer, '>');
    pop_tag(scanner);
    lexer->result_symbol = SELF_CLOSING_TAG_DELIMITER;
    return true;
}

/// Check if the lexer is in error recovery mode
static inline bool in_error_recovery(const bool *valid_symbols) {
    return valid_symbols[PI_TARGET] && valid_symbols[PI_CONTENT] && valid_symbols[COMMENT] &&
           valid_symbols[CHAR_DATA] && valid_symbols[CDATA_CHUNK];
}

/// Check if the lexer is in a char data node
static inline bool in_char_data(TSLexer *lexer) {
    return !lexer->eof(lexer) && lexer->lookahead != '<' && lexer->lookahead != '&';
}

/// Scan for a CharData node
static bool scan_char_data(TSLexer *lexer) {
    bool advanced_once = false;

    while (in_char_data(lexer)) {
        if (lexer->lookahead == ']') {
            lexer->mark_end(lexer);
            advance(lexer);
            if (lexer->lookahead == ']') {
                advance(lexer);
                if (lexer->lookahead == '>') {
                    advance(lexer);
                    if (advanced_once) {
                        lexer->result_symbol = CHAR_DATA;
                        return false;
                    }
                }
            }
        }
        advanced_once = true;
        if (in_char_data(lexer)) {
            advance(lexer);
        }
    }

    if (advanced_once) {
        lexer->mark_end(lexer);
        lexer->result_symbol = CHAR_DATA;
        return true;
    }
    return false;
}

/// Scan for a piece of CData: the text before the next "]", or the "]" characters that do not close the section
static bool scan_cdata_chunk(TSLexer *lexer) {
    bool advanced_once = false;

    while (!lexer->eof(lexer) && lexer->lookahead != ']') {
        advanced_once = true;
        advance(lexer);
    }

    if (!advanced_once) {
        if (lexer->eof(lexer))
            return false;
        advance(lexer);
        lexer->mark_end(lexer);
        if (lexer->lookahead == ']') {
            advance(lexer);
            // "]]>" closes the section
            if (lexer->lookahead == '>')
                return false;
            // of "]]]", only the first "]" is surely data
            if (lexer->lookahead != ']')
                lexer->mark_end(lexer);
        }
    } else {
        lexer->mark_end(lexer);
    }

    lexer->result_symbol = CDATA_CHUNK;
    return true;
}

bool tree_sitter_xml_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    Scanner *scanner = (Scanner *)payload;

    if (in_error_recovery(valid_symbols)) {
        return false;
    }

    if (valid_symbols[PI_TARGET]) {
        return scan_pi_target(lexer, valid_symbols);
    }

    if (valid_symbols[PI_CONTENT]) {
        return scan_pi_content(lexer);
    }

    if (valid_symbols[CHAR_DATA] && scan_char_data(lexer)) {
        return true;
    }

    if (valid_symbols[CDATA_CHUNK]) {
        return scan_cdata_chunk(lexer);
    }

    switch (lexer->lookahead) {
        case '<':
            lexer->mark_end(lexer);
            advance(lexer);
            if (lexer->lookahead == '!') {
                advance(lexer);
                return scan_comment(lexer);
            }
            break;
        case '/':
            if (valid_symbols[SELF_CLOSING_TAG_DELIMITER]) {
                return scan_self_closing_tag_delimiter(scanner, lexer);
            }
            break;
        case '\0':
            break;
        default:
            if (valid_symbols[START_TAG_NAME]) {
                return scan_start_tag_name(scanner, lexer);
            }
            if (valid_symbols[END_TAG_NAME]) {
                return scan_end_tag_name(scanner, lexer);
            }
    }

    return false;
}

void *tree_sitter_xml_external_scanner_create(void) { return ts_calloc(1, sizeof(Scanner)); }

void tree_sitter_xml_external_scanner_destroy(void *payload) {
    Scanner *scanner = (Scanner *)payload;
    array_delete(&scanner->tags);
    ts_free(scanner);
}

unsigned tree_sitter_xml_external_scanner_serialize(void *payload, char *buffer) {
    Scanner *scanner = (Scanner *)payload;
    unsigned length = scanner->tags.size * sizeof(uint32_t);

    memcpy(buffer, &scanner->overflow, sizeof scanner->overflow);
    if (length > 0) {
        memcpy(&buffer[sizeof scanner->overflow], scanner->tags.contents, length);
    }
    return sizeof scanner->overflow + length;
}

void tree_sitter_xml_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    Scanner *scanner = (Scanner *)payload;
    array_clear(&scanner->tags);
    scanner->overflow = 0;

    if (length < sizeof scanner->overflow)
        return;

    memcpy(&scanner->overflow, buffer, sizeof scanner->overflow);
    uint32_t count = (length - sizeof scanner->overflow) / sizeof(uint32_t);
    if (count > 0) {
        array_reserve(&scanner->tags, count);
        memcpy(scanner->tags.contents, &buffer[sizeof scanner->overflow], count * sizeof(uint32_t));
        scanner->tags.size = count;
    }
}

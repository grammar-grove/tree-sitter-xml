#pragma once

#include "tree_sitter/parser.h"
#include <string.h>

enum TokenType {
    PI_TARGET,
    PI_CONTENT,
    COMMENT,

    #ifdef TS_XML
    CHAR_DATA,
    CDATA_CHUNK,
    XML_MODEL,
    XML_STYLESHEET,
    START_TAG_NAME,
    END_TAG_NAME,
    ERRONEOUS_END_NAME,
    SELF_CLOSING_TAG_DELIMITER,
    #endif
};

/// Advance the lexer if the next token matches the given character
#define advance_if_eq(lexer, chr) \
    if (!lexer->eof(lexer) && (lexer)->lookahead == (chr)) advance((lexer)); else return false

#ifdef _WIN32
#undef max
#undef min
#endif

/// Advance the lexer to the next token
static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

/// NameStartChar of https://www.w3.org/TR/xml/#NT-NameStartChar; common/common.mjs holds the same ranges. ~keep
static inline bool is_valid_name_start_char(int32_t c) {
    static const int32_t ranges[][2] = {
        {':', ':'},       {'A', 'Z'},       {'_', '_'},        {'a', 'z'},       {0xC0, 0xD6},
        {0xD8, 0xF6},     {0xF8, 0x2FF},    {0x370, 0x37D},    {0x37F, 0x1FFF},  {0x200C, 0x200D},
        {0x2070, 0x218F}, {0x2C00, 0x2FEF}, {0x3001, 0xD7FF},  {0xF900, 0xFDCF}, {0xFDF0, 0xFFFD},
        {0x10000, 0xEFFFF},
    };
    for (unsigned i = 0; i < sizeof ranges / sizeof ranges[0]; ++i) {
        if (c >= ranges[i][0] && c <= ranges[i][1])
            return true;
    }
    return false;
}

/// NameChar of https://www.w3.org/TR/xml/#NT-NameChar
static inline bool is_valid_name_char(int32_t c) {
    return is_valid_name_start_char(c) || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == 0xB7 ||
           (c >= 0x300 && c <= 0x36F) || (c >= 0x203F && c <= 0x2040);
}

/// Scan for the target of a PI node
static bool scan_pi_target(TSLexer *lexer, const bool *valid_symbols) {
    // Long enough to tell "xml-stylesheet" from a longer name.
    char head[16] = {0};
    unsigned length = 0;
    #ifndef TS_XML
    (void)valid_symbols;
    #endif

    if (!is_valid_name_start_char(lexer->lookahead))
        return false;

    while (is_valid_name_char(lexer->lookahead)) {
        if (length < sizeof head - 1) {
            head[length++] = lexer->lookahead < 0x80 ? (char)lexer->lookahead : '?';
        }
        advance(lexer);
    }
    lexer->mark_end(lexer);

    // "xml" in any case is reserved for the XML and text declarations.
    if (length == 3 && (head[0] | 0x20) == 'x' && (head[1] | 0x20) == 'm' && (head[2] | 0x20) == 'l')
        return false;
    #ifdef TS_XML
    if (valid_symbols[XML_MODEL] && strcmp(head, "xml-model") == 0)
        return false;
    if (valid_symbols[XML_STYLESHEET] && strcmp(head, "xml-stylesheet") == 0)
        return false;
    #endif

    lexer->result_symbol = PI_TARGET;
    return true;
}

/// Scan for the content of a PI node: everything up to "?>", which is left to the grammar
static bool scan_pi_content(TSLexer *lexer) {
    while (!lexer->eof(lexer)) {
        if (lexer->lookahead == '?') {
            lexer->mark_end(lexer);
            advance(lexer);
            if (lexer->lookahead == '>') {
                lexer->result_symbol = PI_CONTENT;
                return true;
            }
        } else {
            advance(lexer);
        }
    }

    // An unclosed PI takes the rest of the file, to be followed by a missing "?>". Failing here would have every
    // later "<?" scan to the end again, which is quadratic.
    lexer->mark_end(lexer);
    lexer->result_symbol = PI_CONTENT;
    return true;
}

/// Scan for a Comment node
static bool scan_comment(TSLexer *lexer) {
    advance_if_eq(lexer, '-');
    advance_if_eq(lexer, '-');

    while (!lexer->eof(lexer)) {
        if (lexer->lookahead == '-') {
            advance(lexer);
            if (lexer->lookahead == '-') {
                advance(lexer);
                break;
            }
        } else {
            advance(lexer);
        }
    }

    if (lexer->lookahead == '>') {
        advance(lexer);
        lexer->mark_end(lexer);
        lexer->result_symbol = COMMENT;
        return true;
    }

    return false;
}

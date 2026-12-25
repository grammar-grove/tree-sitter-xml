/**
 * @file Tree-sitter grammar definition for XML
 * @author ObserverOfTime
 * @license MIT
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

import * as c from "../common/common.mjs";

const O = optional;

export default grammar({
  name: "xml",

  externals: ($) => [
    // DTD
    $.PITarget,
    $._pi_content,
    $.Comment,

    // XML
    $.CharData,
    $._cdata_chunk,
    "xml-model",
    "xml-stylesheet",
    $._start_tag_name,
    $._end_tag_name,
    $._erroneous_end_name,
    "/>",
  ],

  extras: (_) => [],

  supertypes: ($) => [$._markupdecl, $._AttType, $._EnumeratedType, $._EntityDecl, $._Reference],

  conflicts: ($) => [
    [$.AttlistDecl, $.AttDef],
    // whether a system literal follows the public one shows only after the space
    [$.ExternalID, $.PublicID],
  ],

  word: ($) => $.Name,

  rules: {
    document: ($) => prec(2, seq(O($._S), O($.prolog), field("root", $.element), repeat($._Misc))),

    prolog: ($) =>
      choice(
        seq($.XMLDecl, repeat($._Misc)),
        seq(O($.XMLDecl), repeat($._Misc), $.doctypedecl, repeat($._Misc)),
        repeat1($._Misc),
      ),

    _Misc: ($) => choice($.PI, $.StyleSheetPI, $.XmlModelPI, $.Comment, $._S),

    XMLDecl: ($) => seq("<?", "xml", $._VersionInfo, O($._EncodingDecl), O($._SDDecl), O($._S), "?>"),

    _SDDecl: ($) => seq($._S, "standalone", $._Eq, c.str(choice("yes", "no"))),

    doctypedecl: ($) =>
      seq(
        "<!",
        "DOCTYPE",
        $._S,
        $.Name,
        O(seq($._S, $.ExternalID)),
        O($._S),
        O(seq("[", O($._intSubset), "]", O($._S))),
        ">",
      ),

    _intSubset: ($) => repeat1(choice($._markupdecl, $._DeclSep)),

    element: ($) => choice($.EmptyElemTag, seq($.STag, O($.content), $.ETag)),

    EmptyElemTag: ($) => seq("<", alias($._start_tag_name, $.Name), c.rseq($._S, $.Attribute), O($._S), "/>"),

    Attribute: ($) => seq($.Name, $._Eq, $.AttValue),

    STag: ($) => seq("<", alias($._start_tag_name, $.Name), c.rseq($._S, $.Attribute), O($._S), ">"),

    ETag: ($) => seq("</", alias($._end_tag_name, $.Name), O($._S), ">"),

    _ErroneousETag: ($) => seq("</", alias($._erroneous_end_name, $.ERROR), O($._S), ">"),

    content: ($) => repeat1(choice($.CharData, $.element, $._Reference, $.CDSect, $.PI, $.Comment)),

    CDSect: ($) => prec.left(seq($.CDStart, optional(alias($._cdata_body, $.CData)), "]]>")),

    // The scanner splits the data at each "]", so that data ending in "]" stops before the closing "]]>". ~keep
    _cdata_body: ($) => repeat1($._cdata_chunk),

    CDStart: (_) => seq("<![", "CDATA", "["),

    StyleSheetPI: ($) => seq("<?", "xml-stylesheet", c.rseq($._S, $.PseudoAtt), O($._S), "?>"),

    XmlModelPI: ($) => seq("<?", "xml-model", c.rseq($._S, $.PseudoAtt), O($._S), "?>"),

    PseudoAtt: ($) => seq($.Name, $._Eq, $.PseudoAttValue),

    PseudoAttValue: ($) => choice(c.att_value($, '"'), c.att_value($, "'")),

    ...c.rules,
  },
});

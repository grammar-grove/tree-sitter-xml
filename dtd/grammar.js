/**
 * @file Tree-sitter grammar definition for DTD
 * @author ObserverOfTime
 * @license MIT
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

import * as c from "../common/common.mjs";

const O = optional;

export default grammar({
  name: "dtd",

  externals: ($) => [$.PITarget, $._pi_content, $.Comment],

  extras: (_) => [],

  supertypes: ($) => [$._markupdecl, $._AttType, $._EnumeratedType, $._EntityDecl, $._Reference],

  conflicts: ($) => [
    [$.AttlistDecl, $.AttDef],
    // whether a system literal follows the public one shows only after the space
    [$.ExternalID, $.PublicID],
  ],

  word: ($) => $.Name,

  rules: {
    extSubset: ($) => seq(O($.TextDecl), repeat($._extSubsetDecl)),

    // unlike the XML declaration, a text declaration may leave out the version but not both
    TextDecl: ($) => seq("<?", "xml", choice(seq($._VersionInfo, O($._EncodingDecl)), $._EncodingDecl), O($._S), "?>"),

    _extSubsetDecl: ($) => choice($._markupdecl, $.conditionalSect, $._DeclSep),

    conditionalSect: ($) =>
      seq("<![", O($._S), c.ref($, "IGNORE", "INCLUDE"), O($._S), "[", repeat($._extSubsetDecl), "]]>"),

    ...c.rules,
  },
});

/// <reference types="tree-sitter-cli/dsl" />
// Tree-sitter grammar for Kara (.kr) — https://github.com/karawangdev/kara

module.exports = grammar({
  name: 'kara',

  extras: ($) => [/\s/, $.line_comment, $.block_comment],

  word: ($) => $.identifier,

  rules: {
    source_file: ($) => repeat($._declaration),

    _declaration: ($) =>
      choice(
        $.unit_declaration,
        $.schema_declaration,
        $.sensor_declaration,
        $.actuator_declaration,
        $.rule_declaration
      ),

    unit_declaration: ($) => seq('unit', field('name', $.identifier)),

    schema_declaration: ($) =>
      seq('schema', field('name', $.identifier), '{', repeat($.schema_field), '}'),

    schema_field: ($) =>
      seq(field('name', $.identifier), ':', field('type', $.identifier)),

    sensor_declaration: ($) =>
      seq('sensor', field('name', $.identifier), ':', field('unit', $.identifier), $.driver_binding),

    actuator_declaration: ($) =>
      seq('actuator', field('name', $.identifier), ':', field('kind', $.identifier), $.driver_binding),

    driver_binding: ($) =>
      seq('@', field('driver', $.identifier), optional($.named_arg_list)),

    named_arg_list: ($) =>
      seq('(', optional(seq($.named_arg, repeat(seq(',', $.named_arg)))), ')'),

    named_arg: ($) =>
      seq(field('key', $.identifier), ':', field('value', $.value)),

    rule_declaration: ($) =>
      seq(
        'rule',
        field('name', $.identifier),
        'every',
        field('interval', $.quantity),
        field('body', $.rule_block),
        optional(seq('failsafe', field('failsafe', $.block)))
      ),

    rule_block: ($) =>
      seq(
        '{',
        repeat(
          choice(
            $.schedule_directive,
            $.hysteresis_directive,
            $.ai_decide_directive,
            $.if_statement,
            $.action_call
          )
        ),
        '}'
      ),

    schedule_directive: ($) => seq('schedule', $.time_range),
    hysteresis_directive: ($) => seq('hysteresis', $.number),
    ai_decide_directive: ($) =>
      seq('ai_decide', field('schema', $.identifier), optional(seq('min_confidence', $.number))),

    block: ($) => seq('{', repeat($.action_call), '}'),

    if_statement: ($) =>
      seq(
        'if',
        field('condition', $.condition),
        field('consequence', $.block),
        optional(seq('else', field('alternative', $.block)))
      ),

    condition: ($) =>
      choice(
        prec.left(1, seq($.condition, '||', $.condition)),
        prec.left(2, seq($.condition, '&&', $.condition)),
        prec.left(3, seq($.value, choice('==', '!=', '<', '<=', '>', '>='), $.value))
      ),

    action_call: ($) =>
      seq(field('target', $.identifier), '.', field('method', $.identifier), $.named_arg_list),

    value: ($) =>
      choice($.quantity, $.hex_number, $.number, $.string_literal, $.boolean_literal, $.identifier),

    time_range: (_) => /[0-2][0-9]:[0-5][0-9]-[0-2][0-9]:[0-5][0-9]/,
    quantity: (_) => /[0-9]+(?:\.[0-9]+)?(?:ms|s|m|h|bar|psi|C|F|K|%)/,
    hex_number: (_) => /0x[0-9A-Fa-f]+/,
    number: (_) => /[0-9]+(?:\.[0-9]+)?/,
    boolean_literal: (_) => choice('true', 'false'),
    string_literal: (_) => seq('"', repeat(choice(/[^"\\]+/, /\\["\\ntr0]/)), '"'),
    identifier: (_) => /[a-zA-Z_][a-zA-Z0-9_]*/,
    line_comment: (_) => token(seq('//', /.*/)),
    block_comment: (_) => token(seq('/*', /[^*]*\*+([^/*][^*]*\*+)*/, '/')),
  },
});

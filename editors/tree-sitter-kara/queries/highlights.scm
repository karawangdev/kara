; Kara (.kr) tree-sitter highlights

[
  "unit"
  "schema"
  "sensor"
  "actuator"
  "rule"
  "every"
  "failsafe"
  "schedule"
  "hysteresis"
  "ai_decide"
  "min_confidence"
  "if"
  "else"
] @keyword

(boolean_literal) @constant.builtin
(quantity) @number
(time_range) @number
(hex_number) @number
(number) @number
(string_literal) @string
(line_comment) @comment
(block_comment) @comment

(unit_declaration name: (identifier) @type)
(schema_declaration name: (identifier) @type)
(sensor_declaration name: (identifier) @variable unit: (identifier) @type)
(actuator_declaration name: (identifier) @variable kind: (identifier) @type)
(rule_declaration name: (identifier) @function)
(driver_binding driver: (identifier) @attribute)
(named_arg key: (identifier) @variable.parameter)
(action_call method: (identifier) @function.method)

[
  "@"
  ":"
  "=="
  "!="
  "<="
  ">="
  "&&"
  "||"
  "<"
  ">"
] @operator

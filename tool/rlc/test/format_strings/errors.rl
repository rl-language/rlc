# RUN: split-file %s %t
# RUN: not rlc %t/margin.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=MARGIN
# RUN: not rlc %t/blank.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=BLANK
# RUN: not rlc %t/mixed.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=MIXED
# RUN: not rlc %t/unclosed_value.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=VALUE
# RUN: not rlc %t/unclosed_string.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=STRING
# RUN: not rlc %t/opening.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=OPENING
# RUN: not rlc %t/leader.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=LEADER
# RUN: not rlc %t/missing_end.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=END
# RUN: not rlc %t/stray_end.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=STRAY
# RUN: not rlc %t/misaligned.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=ALIGN
# RUN: not rlc %t/colon.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=COLON
# RUN: not rlc %t/expression.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=EXPRESSION
# RUN: not rlc %t/gen.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=GEN
# RUN: not rlc %t/two_names_in.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=TWOIN
# RUN: not rlc %t/missing_name.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=NAME
# RUN: not rlc %t/missing_keyword.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=KEYWORD

# MARGIN: margin.rl:4:3: error: this line is indented less than the closing """ of its format string
# BLANK: blank.rl:5:1: error: a blank line of a format string must be empty, without spaces or tabs
# MIXED: mixed.rl:4:5: error: format string mixes tabs and spaces in its indentation
# VALUE: unclosed_value.rl:4:15: error: the value inserted here is not closed by @
# STRING: unclosed_string.rl:3:12: error: format string is never closed by a line starting with """
# OPENING: opening.rl:3:15: error: the opening """ of a format string can only be followed by the leader character and the end of the line
# LEADER: leader.rl:3:15: error: the leader of a format string must be one of @ $ ? `, not %
# END: missing_end.rl:4:9: error: missing @end for this @if
# STRAY: stray_end.rl:4:9: error: this directive closes no @if or @for
# ALIGN: misaligned.rl:6:11: error: this directive must be at the same column as the @if it closes
# COLON: colon.rl:4:9: error: missing ':' at the end of @if
# EXPRESSION: expression.rl:4:14: error: unexpected text after the inserted expression
# GEN: gen.rl:3:5: error: the body of a gen must be a single format string
# TWOIN: two_names_in.rl:4:19: error: expected 'of' after the loop variables, only loops over fields declare more than one
# NAME: missing_name.rl:4:17: error: expected the name of a loop variable after ','
# KEYWORD: missing_keyword.rl:4:16: error: expected 'in' or 'of' after the loop variable

#--- margin.rl
import string
fun f() -> String:
    return """
  too far left
        """
#--- blank.rl
import string
fun f() -> String:
    return """
        a
    
        b
        """
#--- mixed.rl
import string
fun f() -> String:
    return """
    	a
        """
#--- unclosed_value.rl
import string
fun f() -> String:
    return """
        hello @name
        """
#--- unclosed_string.rl
import string
fun f() -> String:
    return """
        hello
#--- opening.rl
import string
fun f() -> String:
    return """ text
        """
#--- leader.rl
import string
fun f() -> String:
    return """%
        """
#--- missing_end.rl
import string
fun f(Bool x) -> String:
    return """
        @if x:
            a
        """
#--- stray_end.rl
import string
fun f(Bool x) -> String:
    return """
        @end
        """
#--- misaligned.rl
import string
fun f(Bool x) -> String:
    return """
        @if x:
            a
          @end
        """
#--- colon.rl
import string
fun f(Bool x) -> String:
    return """
        @if x
        @end
        """
#--- expression.rl
import string
fun f(Int x) -> String:
    return """
        a @x y@
        """
#--- gen.rl
import string
gen f():
    let x = 0
    return x
#--- two_names_in.rl
import string
fun f(Int[2] xs) -> String:
    return """
        @for a, b in xs:
        @a@
        @end
        """
#--- missing_name.rl
import string
fun f(Int[2] xs) -> String:
    return """
        @for a, of xs:
        @a@
        @end
        """
#--- missing_keyword.rl
import string
fun f(Int[2] xs) -> String:
    return """
        @for a xs:
        @a@
        @end
        """

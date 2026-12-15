/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

#include <memory/vaddr.h>

word_t parse_factor(int* pos, bool* done);
word_t parse_term(int* pos, bool* done);
word_t parse_expr(int* pos, bool* done);
word_t parse_eq(int* pos, bool* done);
word_t parse_and(int* pos, bool* done);

enum {
  TK_NOTYPE = 256, TK_EQ, TK_NEQ, TK_GRT, TK_LET,
  TK_NUM, TK_LEQ, TK_GEQ, TK_REG, TK_AND
  /* TODO: Add more token types */

};

static struct rule {
  const char *regex;
  int token_type;
} rules[] = {

  /* TODO: Add more rules.
   * Pay attention to the precedence level of different rules.
   */

  {"[ \t]+", TK_NOTYPE},    // spaces
  {"\\$[a-z0-9]+", TK_REG}, // registers
  {"0[xX][0-9a-fA-F]+", TK_NUM},     // hex numbers
  {"[0-9]+", TK_NUM},   // dec numbers
  {"\\+", '+'},         // plus
  {"\\&\\&", TK_AND},     // logical and
  {"==", TK_EQ},        // equal
  {"!=", TK_NEQ},       // not equal
  {"<=", TK_LEQ},       // less and equal
  {">=", TK_GEQ},       // greater and equal
  {">",  TK_GRT},       // greater
  {"<",  TK_LET},       // less
  {"\\*",   '*'},       // multiple / pointer
  {"-",     '-'},       // minus
  {"/",     '/'},       // divide
  {"\\(",   '('},       // left 
  {"\\)",   ')'},       // right
  {"=",     '='},       // equal
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
  int value;
} Token;

static Token tokens[32] __attribute__((used)) = {};
static int nr_token __attribute__((used))  = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);

        position += substr_len;

        /* TODO: Now a new token is recognized with rules[i]. Add codes
         * to record the token in the array `tokens'. For certain types
         * of tokens, some extra actions should be performed.
         */

        switch (rules[i].token_type) {
          case TK_NOTYPE: break;

          case TK_NUM:
            if (substr_len >= (int)sizeof(tokens[nr_token].str)) return false;
            if (nr_token >= 32) return false;
            strncpy(tokens[nr_token].str, substr_start, substr_len); 
            tokens[nr_token].str[substr_len] = '\0';
            tokens[nr_token].type = rules[i].token_type; 
            tokens[nr_token].value = (int)strtol(tokens[nr_token].str, NULL, 10);
            nr_token++;
            break;

          case TK_EQ:
          case TK_NEQ:
          case TK_GEQ:
          case TK_LEQ:
          case TK_GRT:
          case TK_LET:
          case TK_REG:
          case '-':
          case '*':
          case '/':
          case '+':
          case '(':
          case ')':
          case '=':
            if (substr_len >= (int)sizeof(tokens[nr_token].str)) return false;
            if (nr_token >= 32) return false;
            strncpy(tokens[nr_token].str, substr_start, substr_len); 
            tokens[nr_token].str[substr_len] = '\0';
            tokens[nr_token].type = rules[i].token_type; 
            nr_token++;
            break;
          default: TODO();
        }

        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

word_t parse_factor(int* pos, bool* done) {
  if (!(*done)) return 0;
  Token* t = &tokens[*pos];

  if(t->type == TK_NUM) {
    (*pos)++;
    int base = (t->str[0] == '0' && (t->str[1] == 'x' || t->str[1] == 'X'))? 16: 10;
    return strtol(t->str, NULL, base);
  }

  if (t->type == TK_REG) {
    bool succ = true;
    word_t reg_val = isa_reg_str2val(t->str + 1, &succ);
    if (!succ) (*done) = false;
    (*pos)++;
    return reg_val;
  }

  if (t->type == '(') {
    (*pos)++;
    word_t v = parse_expr(pos, done);
    if ((*pos) >= nr_token || tokens[nr_token].type != ')') {
      (*done) = false;
      return 0;
    }
    return v;
  }

  if (t->type == '-') {
    (*pos)++;
    return (word_t)(-(sword_t)parse_factor(pos, done));
  }

  if (t->type == '*') {
    (*pos)++;
    word_t v = parse_factor(pos, done);
    v = vaddr_read(v, 4);
    return v;
  }

  return 0;
}

word_t parse_term(int* pos, bool* done) {
  word_t v = parse_factor(pos, done);
  while ((*done) == true && (*pos) < nr_token && (tokens[*pos].type == '*' || tokens[*pos].type == '/')) {
    int op = tokens[*pos].type;
    (*pos)++;
    word_t latter_val = parse_factor(pos, done);
    if (op == '*') {
      v = v * latter_val;
    }
    else {
      if (latter_val == 0) {
        (*done) = false;
        return 0;
      }
      v = (word_t)((sword_t)v / (sword_t)latter_val);
    }
  }
  return v;
}

word_t parse_expr(int* pos, bool* done) {
  word_t v = parse_term(pos, done);
  while (*done == true && (*pos) < nr_token && (tokens[*pos].type == '+' || tokens[*pos].type == '-')) {
    int op = tokens[*pos].type;
    (*pos)++;
    word_t latter_val = parse_term(pos, done);
    if (op == '+') {
      v = (word_t)((sword_t)v + (sword_t)latter_val);
    }
    else {
      v = (word_t)((sword_t)v - (sword_t)latter_val);
    }
  }
  return v;
}

word_t parse_eq(int* pos, bool* done) {
  word_t v = parse_expr(pos, done);
  while (*done == true && (*pos) < nr_token && (tokens[*pos].type == TK_EQ || tokens[*pos].type == TK_NEQ)) {
    int op = tokens[*pos].type;
    (*pos)++;
    word_t latter_val = parse_term(pos, done);
    if (op == TK_EQ) {
      v = (word_t)((sword_t)v == (sword_t)latter_val);
    }
    else {
      v = (word_t)((sword_t)v != (sword_t)latter_val);
    }
  }
  return v;
}

word_t parse_and(int* pos, bool* done) {
  word_t v = parse_expr(pos, done);
  while (*done == true && (*pos) < nr_token && (tokens[*pos].type == TK_AND)) {
    (*pos)++;
    word_t latter_val = parse_term(pos, done);
    v = (word_t)((sword_t)v && (sword_t)latter_val);
  }
  return v;
}


word_t expr(char *e, bool *success) {
  if (!make_token(e)) {
    *success = false;
    return 0;
  }

  int pos;
  *success = true;
  word_t v = parse_and(&pos, success);
  if (*success == false || pos != nr_token) {
    *success = false;
  }
  /* TODO: Insert codes to evaluate the expression. */
  // TODO();
  return (*success == true)? v: 0;
}

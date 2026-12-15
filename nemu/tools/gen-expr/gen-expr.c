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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <string.h>

// this should be enough
static char buf[65536] = {};
static char code_buf[65536 + 128] = {}; // a little larger than `buf`
static char *code_format =
"#include <stdio.h>\n"
"int main() { "
"  unsigned result = %s; "
"  printf(\"%%d\", result); "
"  return 0; "
"}";

static char* p;
static char* operations[] = {"==", "!=", "<=", ">=", "+", "-", "*", "/", ">", "<"};
static int operations_num = (int)(sizeof(operations) / sizeof(char*));

static void gen_rand_expr(int depth) {
  // sprintf(buf, "%d", rand()%100);
  int type = rand() % 3;
  int op = rand() % operations_num;
  if (depth == 0) {
    if (rand() % 2 == 1) {
      p += sprintf(p, "%s", "(-");
      p += sprintf(p, "%d", rand()%100);
      p += sprintf(p, "%c", ')');
    }
    else p += sprintf(p, "%d", rand()%100);
    return;
  }
  switch (type) {
    case 0:
      if (rand() % 2 == 1) {
        p += sprintf(p, "%s", "(-");
        p += sprintf(p, "%d", rand()%100);
        p += sprintf(p, "%c", ')');
      }
      else p += sprintf(p, "%d", rand()%100);
      break;
    case 1:
      p += sprintf(p, "%c", '(');
      gen_rand_expr(depth - 1);
      p += sprintf(p, "%c", ')');
      break;
    case 2:
      gen_rand_expr(depth - 1);
      p += sprintf(p, "%s", operations[op]);
      gen_rand_expr(depth - 1);
      break;
    default:
      break;
  }
}

int main(int argc, char *argv[]) {
  int seed = time(0);
  srand(seed);
  int loop = 1;
  if (argc > 1) {
    sscanf(argv[1], "%d", &loop);
  }
  int i;
  for (i = 0; i < loop; i ++) {
    p = buf;

    gen_rand_expr(5);

    p += sprintf(p, "%c", '\0');
    sprintf(code_buf, code_format, buf);

    FILE *fp = fopen("/tmp/.code.c", "w");
    assert(fp != NULL);
    fputs(code_buf, fp);
    fclose(fp);

    int ret = system("gcc /tmp/.code.c -o /tmp/.expr");
    if (ret != 0) continue;

    fp = popen("/tmp/.expr", "r");
    assert(fp != NULL);

    int result;
    ret = fscanf(fp, "%d", &result);
    // printf("ret = %d\n", ret);
    pclose(fp);
    if (ret != 1) continue;
    printf("%d %s\n", result, buf);
  }
  return 0;
}

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#ifdef _WIN32
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#endif

#define MAX_LINE_LENGTH 1024
#define NUM_VARS 26

// Global State
int variables[NUM_VARS]; // A-Z
int *arrays[NUM_VARS];   // A-Z arrays
int array_sizes[NUM_VARS];

typedef struct ProgramLine {
  int lineNumber;
  char *text;
  struct ProgramLine *next;
} ProgramLine;

ProgramLine *programStart = NULL;

// Helper functions for memory/strings
char *strdup_custom(const char *s) {
  char *d = malloc(strlen(s) + 1);
  if (d)
    strcpy(d, s);
  return d;
}

// Program Management
void clear_program() {
  ProgramLine *current = programStart;
  while (current) {
    ProgramLine *next = current->next;
    free(current->text);
    free(current);
    current = next;
  }
  programStart = NULL;

  // Reset variables
  for (int i = 0; i < NUM_VARS; i++) {
    variables[i] = 0;
    if (arrays[i]) {
      free(arrays[i]);
      arrays[i] = NULL;
    }
    array_sizes[i] = 0;
  }
}

void add_line(int lineNumber, const char *text) {
  ProgramLine *newLine = malloc(sizeof(ProgramLine));
  newLine->lineNumber = lineNumber;
  newLine->text = strdup_custom(text);
  newLine->next = NULL;

  if (!programStart || lineNumber < programStart->lineNumber) {
    newLine->next = programStart;
    programStart = newLine;
    return;
  }

  ProgramLine *current = programStart;
  ProgramLine *prev = NULL;

  // Check for exact match to replace
  if (current->lineNumber == lineNumber) {
    free(newLine->text);
    free(newLine);
    free(current->text);
    current->text = strdup_custom(text);
    return;
  }

  while (current && current->lineNumber < lineNumber) {
    prev = current;
    current = current->next;
  }

  if (current && current->lineNumber == lineNumber) {
    // Replace
    free(newLine->text);
    free(newLine);
    free(current->text);
    current->text = strdup_custom(text);
  } else {
    // Insert
    prev->next = newLine;
    newLine->next = current;
  }
}

void remove_line(int lineNumber) {
  ProgramLine *current = programStart;
  ProgramLine *prev = NULL;
  while (current && current->lineNumber != lineNumber) {
    prev = current;
    current = current->next;
  }
  if (current) {
    if (prev) {
      prev->next = current->next;
    } else {
      programStart = current->next;
    }
    free(current->text);
    free(current);
  }
}

// Parsing Utilities
char *skip_whitespace(char *p) {
  while (*p && isspace((unsigned char)*p))
    p++;
  return p;
}

// Expression Parsers prototypes
int parse_expression(char **p);

// Term: Factor * Factor | Factor / Factor
// Factor: Number | Variable | (Expression)
// Expression: Term + Term | Term - Term

int parse_factor(char **p) {
  char *s = skip_whitespace(*p);
  int value = 0;

  if (*s == '(') {
    s++;
    value = parse_expression(&s);
    s = skip_whitespace(s);
    if (*s == ')')
      s++;
  } else if (isdigit((unsigned char)*s)) {
    while (isdigit((unsigned char)*s)) {
      value = value * 10 + (*s - '0');
      s++;
    }
  } else if (isalpha((unsigned char)*s)) {
    int varIdx = toupper((unsigned char)*s) - 'A';
    s++;
    // Check for array access
    char *check = skip_whitespace(s);
    if (*check == '(' || *check == '[') {
      s = check + 1;
      int idx = parse_expression(&s);
      check = skip_whitespace(s);
      if (*check == ')' || *check == ']')
        s = check + 1;

      if (arrays[varIdx] && idx >= 0 && idx < array_sizes[varIdx]) {
        value = arrays[varIdx][idx];
      } else {
        printf("Error: Array index out of bounds or not DIM'd\n");
        value = 0;
      }
    } else {
      value = variables[varIdx];
    }
  }
  *p = s;
  return value;
}

int parse_term(char **p) {
  int left = parse_factor(p);
  char *s = skip_whitespace(*p);
  while (*s == '*' || *s == '/') {
    char op = *s;
    s++;
    int right = parse_factor(&s);
    if (op == '*')
      left *= right;
    else if (right != 0)
      left /= right;
    *p = s;
    s = skip_whitespace(s);
  }
  return left;
}

int parse_expression(char **p) {
  char *s = skip_whitespace(*p);
  // Handle unary minus
  if (*s == '-') {
    s++;
    *p = s;
    return -parse_term(
        p); // This is a bit simplified, usually unary is higher precedence
  }
  // Re-eval for proper precedence if we want to support - (term) better, but
  // let's stick to simple: Actually, full structure: Expr -> Term {(+|-) Term}

  int left = parse_term(p);
  s = skip_whitespace(*p);
  while (*s == '+' || *s == '-') {
    char op = *s;
    s++;
    int right = parse_term(&s);
    if (op == '+')
      left += right;
    else
      left -= right;
    *p = s;
    s = skip_whitespace(s);
  }
  return left;
}

// Commands
void cmd_print(char *args) {
  // args: comma separated list of "string" or expression
  while (*args) {
    args = skip_whitespace(args);
    if (*args == '"') {
      args++;
      while (*args && *args != '"') {
        putchar(*args);
        args++;
      }
      if (*args == '"')
        args++;
    } else {
      int val = parse_expression(&args);
      printf("%d", val);
    }

    args = skip_whitespace(args);
    if (*args == ',') {
      printf(" "); // comma adds space? or tab? usually space or tab
      args++;
    } else {
      break;
    }
  }
  printf("\n");
}

void cmd_dim(char *args) {
  args = skip_whitespace(args);
  if (isalpha((unsigned char)*args)) {
    int varIdx = toupper((unsigned char)*args) - 'A';
    args++;
    args = skip_whitespace(args);
    if (*args == '(' || *args == '[') {
      args++;
      int size = parse_expression(&args);
      // close parens handled inside parse or check here
      args = skip_whitespace(args);
      if (*args == ')' || *args == ']')
        args++;

      if (arrays[varIdx])
        free(arrays[varIdx]);
      arrays[varIdx] = calloc(size, sizeof(int));
      array_sizes[varIdx] = size;
    }
  }
}

// Execute a single line
// Returns -1 to stop, 0 to next line, or >0 for GOTO/IF jump
int execute_line(char *line) {
  char *s = skip_whitespace(line);
  // Extract keyword
  char keyword[16];
  int k = 0;
  while (isalpha((unsigned char)*s) && k < 15) {
    keyword[k++] = toupper((unsigned char)*s++);
  }
  keyword[k] = '\0';

  s = skip_whitespace(s);

  if (strcmp(keyword, "PRINT") == 0) {
    cmd_print(s);
  } else if (strcmp(keyword, "LET") == 0) {
    // LET A = 5 or LET A[1] = 5
    if (isalpha((unsigned char)*s)) {
      int varIdx = toupper((unsigned char)*s) - 'A';
      s++;
      int arrayIdx = -1;
      char *check = skip_whitespace(s);
      if (*check == '(' || *check == '[') {
        s = check + 1;
        arrayIdx = parse_expression(&s);
        check = skip_whitespace(s);
        if (*check == ')' || *check == ']')
          s = check + 1;
      }

      s = skip_whitespace(s);
      if (*s == '=') {
        s++;
        int val = parse_expression(&s);
        if (arrayIdx != -1) {
          if (arrays[varIdx] && arrayIdx >= 0 &&
              arrayIdx < array_sizes[varIdx]) {
            arrays[varIdx][arrayIdx] = val;
          } else {
            printf("Runtime Error: Array bounds\n");
          }
        } else {
          variables[varIdx] = val;
        }
      }
    }
  } else if (strcmp(keyword, "GOTO") == 0) {
    int target = parse_expression(&s);
    return target;
  } else if (strcmp(keyword, "IF") == 0) {
    // IF expr OP expr THEN GOTO line
    // Simplified: IF expr GOTO line  or IF expr THEN statement
    // Reqs say "Conditional jump"
    // Let's implement IF expr rel_op expr THEN GOTO dest / or just dest
    // Or IF expr != 0 THEN ...
    // Let's parse expr, check relation
    int left = parse_expression(&s);
    s = skip_whitespace(s);
    char op[3] = {0};
    if (*s == '<' || *s == '>' || *s == '=' || *s == '!') {
      op[0] = *s++;
      if (*s == '=' || *s == '>')
        op[1] = *s++;
    }
    int right = parse_expression(&s);

    int cond = 0;
    if (strcmp(op, "=") == 0 || strcmp(op, "==") == 0)
      cond = (left == right);
    else if (strcmp(op, "<") == 0)
      cond = (left < right);
    else if (strcmp(op, ">") == 0)
      cond = (left > right);
    else if (strcmp(op, "<=") == 0)
      cond = (left <= right);
    else if (strcmp(op, ">=") == 0)
      cond = (left >= right);
    else if (strcmp(op, "!=") == 0 || strcmp(op, "<>") == 0)
      cond = (left != right);

    if (cond) {
      s = skip_whitespace(s);
      char kw2[10];
      int i = 0;
      while (isalpha((unsigned char)*s) && i < 9)
        kw2[i++] = toupper((unsigned char)*s++);
      kw2[i] = '\0';
      if (strcmp(kw2, "THEN") == 0) {
        s = skip_whitespace(s);
        // If next is number, GOTO it
        if (isdigit((unsigned char)*s)) {
          return parse_expression(&s);
        }
        // If next is GOTO
        // Let's just recurse execute_line? Or parsing "GOTO" explicitly.
        if (strncasecmp(s, "GOTO", 4) == 0) {
          s += 4;
          return parse_expression(&s);
        }
      }
    }
  } else if (strcmp(keyword, "END") == 0) {
    return -1;
  } else if (strcmp(keyword, "DIM") == 0) {
    cmd_dim(s);
  } else if (strcmp(keyword, "REM") == 0) {
    // Comment
  }

  return 0; // Next line
}

void cmd_run() {
  ProgramLine *current = programStart;
  while (current) {
    int res = execute_line(current->text);
    if (res == -1)
      break; // END
    if (res > 0) {
      // GOTO
      ProgramLine *found = programStart;
      while (found && found->lineNumber != res)
        found = found->next;
      if (!found) {
        printf("Runtime Error: Line %d not found\n", res);
        break;
      }
      current = found;
    } else {
      current = current->next;
    }
  }
}

void cmd_list() {
  ProgramLine *current = programStart;
  while (current) {
    printf("%d %s\n", current->lineNumber, current->text);
    current = current->next;
  }
}

void cmd_save(char *filename) {
  filename = skip_whitespace(filename);
  FILE *f = fopen(filename, "w");
  if (!f) {
    perror("Error saving");
    return;
  }
  ProgramLine *current = programStart;
  while (current) {
    fprintf(f, "%d %s\n", current->lineNumber, current->text);
    current = current->next;
  }
  fclose(f);
  printf("Saved to %s\n", filename);
}

void cmd_load(char *filename) {
  filename = skip_whitespace(filename);
  clear_program();
  FILE *f = fopen(filename, "r");
  if (!f) {
    perror("Error loading");
    return;
  }
  char buf[MAX_LINE_LENGTH];
  while (fgets(buf, sizeof(buf), f)) {
    char *s = buf;
    while (isspace((unsigned char)*s))
      s++;
    if (!*s)
      continue;
    if (isdigit((unsigned char)*s)) {
      int ln = 0;
      while (isdigit((unsigned char)*s)) {
        ln = ln * 10 + (*s - '0');
        s++;
      }
      s = skip_whitespace(s);
      if (*s) {
        // strip newline
        char *nl = strchr(s, '\n');
        if (nl)
          *nl = '\0';
        add_line(ln, s);
      }
    }
  }
  fclose(f);
  printf("Loaded %s\n", filename);
}

int main(int argc, char **argv) {
  char input[MAX_LINE_LENGTH];
  printf("Tiny BASIC Interpreter\n");

  while (1) {
    printf("> ");
    if (!fgets(input, sizeof(input), stdin))
      break;

    char *s = skip_whitespace(input);
    if (*s == '\0')
      continue;

    // Check if line starts with number
    if (isdigit((unsigned char)*s)) {
      int ln = 0;
      while (isdigit((unsigned char)*s)) {
        ln = ln * 10 + (*s - '0');
        s++;
      }
      s = skip_whitespace(s);
      // remove newline
      char *nl = strchr(s, '\n');
      if (nl)
        *nl = '\0';

      if (*s == '\0') {
        remove_line(ln);
      } else {
        add_line(ln, s);
      }
    } else {
      // Immediate command
      char *nl = strchr(s, '\n');
      if (nl)
        *nl = '\0';

      char keyword[16];
      int i = 0;
      char *kptr = s;
      while (isalpha((unsigned char)*kptr) && i < 15) {
        keyword[i++] = toupper((unsigned char)*kptr++);
      }
      keyword[i] = '\0';

      if (strcmp(keyword, "RUN") == 0)
        cmd_run();
      else if (strcmp(keyword, "LIST") == 0)
        cmd_list();
      else if (strcmp(keyword, "NEW") == 0)
        clear_program();
      else if (strcmp(keyword, "QUIT") == 0)
        exit(0);
      else if (strcmp(keyword, "SAVE") == 0)
        cmd_save(skip_whitespace(kptr));
      else if (strcmp(keyword, "LOAD") == 0)
        cmd_load(skip_whitespace(kptr));
      else {
        // Try executing as a statement
        execute_line(s);
      }
    }
  }
  return 0;
}

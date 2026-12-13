# Viva preparation (Bangla) — C Minor Compiler written in C

**প্রশ্ন: কোন programming language দিয়ে compiler বানিয়েছ?**
উত্তর: ISO C11। আমার source files `src/` folder-এ `.c` এবং `.h`। input language-এর নাম C Minor; compiler নিজে C দিয়ে তৈরি।

**প্রশ্ন: `src/main.c` কী করে?**
উত্তর: `main()` command নেয়, input file পড়ে, তারপর lexer, parser, semantics ও IR stage call করে। assembly লাগলে `llc` চালায়।

**প্রশ্ন: Lexer কী?**
উত্তর: এটি source text থেকে token বানায়। যেমন `int a=5;` থেকে `int`, `a`, `=`, `5`, `;` বের করে। `lexer.c`-এর `lex_source()` এই কাজ করে।

**প্রশ্ন: Parser কী?**
উত্তর: token-এর ক্রম grammar অনুযায়ী ঠিক কিনা দেখে। এখানে recursive-descent parser ব্যবহার করা হয়েছে। `parser.c`-এ operator precedence-এর জন্য আলাদা function আছে।

**প্রশ্ন: AST কী?**
উত্তর: Abstract Syntax Tree। source statement ও expression tree আকারে রাখে। `--dump-ast` দিয়ে দেখা যায়। `a + b * 3`-এ multiply node আগে nested হয়, তারপর add।

**প্রশ্ন: Semantic analysis কী?**
উত্তর: grammar ঠিক হলেও কিছু code ভুল হতে পারে। যেমন undeclared variable, একই scope-এ দুইবার declaration, ভুল return value, ভুল function argument count। এগুলো `semantics.c` check করে।

**প্রশ্ন: Symbol table কী?**
উত্তর: প্রতিটি variable এবং function-এর নাম, ID, scope, position, function signature রাখে। `--dump-symbols` দিলে দেখা যায়।

**প্রশ্ন: Scope কী?**
উত্তর: কোন variable কোথায় ব্যবহার করা যাবে। inner block-এ একই নামের নতুন variable থাকলে সেটি outer variable-কে shadow করে। আলাদা symbol ID দিয়ে তাদের আলাদা রাখা হয়।

**প্রশ্ন: Intermediate Representation কী?**
উত্তর: source এবং machine code-এর মাঝের সহজ code। আমার `ir.c` ফাইলে `load`, `store`, `t0 = ...`, `ifzero`, `goto`, `call`, `return` instruction তৈরি হয়। এটি LLVM IR থেকে আলাদা।

**প্রশ্ন: `for` loop-এ `continue` কোথায় যায়?**
উত্তর: update expression-এ যায়, তারপর condition check করে। `ir.c`-এ update label আলাদা রাখা হয়েছে।

**প্রশ্ন: Short circuit কী?**
উত্তর: `0 && expr` হলে expr execute হয় না, `1 || expr` হলেও expr execute হয় না। IR-এর conditional branch দিয়ে এটি করা হয়েছে।

**প্রশ্ন: LLVM কেন ব্যবহার করা হয়েছে?**
উত্তর: Student IR থেকে আমি `llvm.c` দিয়ে LLVM IR লিখি। LLVM-এর অনুমোদিত `llc` backend সেই IR থেকে Linux assembly বানায়। Backend-এর instruction selection নিজে লিখিনি; SRS অনুযায়ী সেটি LLVM-এর দায়িত্ব।

**প্রশ্ন: Run sequence কী?**
উত্তর: `make` দিয়ে C compiler program `cminorcc` build; তারপর `./cminorcc examples/B3_loops.cm -o demo.s`; এরপর `gcc -c demo.s -o demo.o`; তারপর `gcc -no-pie demo.o -o demo` ও `./demo`।

**প্রশ্ন: শিক্ষক যদি জিজ্ঞেস করেন সব requirement pass করেছে?**
উত্তর: না, সব requirement-এর final proof এখনো সম্পূর্ণ নয়। GCC build, stage tests, mutation tests ও LLVM IR development smoke tests হয়েছে। অনুমোদিত `llc` দিয়ে assembly/object/executable test এবং final traceability acceptance WSL/Ubuntu-তে শেষ করতে হবে।

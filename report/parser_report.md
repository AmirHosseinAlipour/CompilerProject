# گزارش پیاده‌سازی تحلیلگر نحوی (Parser) و درخت نحو انتزاعی (AST) زبان MiniC

## ۱. خلاصه و هدف
تحلیلگر نحوی (Syntax Analyzer) زبان **MiniC** بر پایهٔ گرامر **LL(1)** بدون تعارض (مطابق [Parser.md](file:///c:/Users/user/Downloads/Telegram%20Desktop/Parser.md)) و با روش **Recursive Descent (Top-Down)** پیاده‌سازی شده است. این بخش دنبالهٔ توکن‌های تولیدشده توسط `Lexer` را تجزیه می‌کند، در صورت صحت نحوی یک **درخت نحو انتزاعی (AST)** یکپارچه می‌سازد، و در صورت وجود خطاهای نحوی با **Panic-Mode Synchronization** به تحلیل ادامه می‌دهد تا چند خطا در یک اجرا گزارش شوند.

---

## ۲. ساختار فایل‌ها و ماژول‌ها

| فایل | نقش و مسئولیت |
|---|---|
| [include/AST.h](../include/AST.h) | تعریف `enum class DataType`، `enum class NodeType`، ساختار `ASTNode` و توابع ساخت، چاپ و آزادسازی AST |
| [src/AST.cpp](../src/AST.cpp) | پیاده‌سازی توابع `createASTNode`، `addASTChild`، `printAST`، `deleteAST` و نگاشت‌های متنی enumها |
| [include/Parser.h](../include/Parser.h) | تعریف `struct SyntaxError` و رابط کلاس `Parser` (`parse()`, `getErrors()`, `hasErrors()`) |
| [src/Parser.cpp](../src/Parser.cpp) | پیاده‌سازی پارسر Recursive Descent مطابق جدول LL(1)، تولید AST و بازیابی خطا با Panic Mode |
| [tests/test_parser.cpp](../tests/test_parser.cpp) | مجموعه تست‌های واحد شامل اعلان‌ها، حلقه‌ها و دستورات، اولویت عملگرها، محدودیت‌های LL(1) و بازیابی چندخطایی |

---

## ۳. ساختار داده‌های AST (`AST.h` و `AST.cpp`)

### ۳.۱. انواع داده (`DataType`)
در [include/AST.h](../include/AST.h#L13-L19)، نوع `enum class DataType` با پنج مقدار زیر تعریف شده است:
- `INT`، `BOOL`، `FLOAT`، `VOID`، `UNKNOWN`
- در فاز تحلیل نحوی تمامی گره‌ها به‌صورت پیش‌فرض با مقدار `DataType::UNKNOWN` ساخته می‌شوند تا در مرحلهٔ **تحلیل معنایی (Type Checking)** مقداردهی و بررسی شوند.

### ۳.۲. گره یکپارچه `ASTNode`
ساختار `ASTNode` ([include/AST.h](../include/AST.h#L56-L63)) شامل فیلدهای زیر است:
- `type` (`NodeType`): نوع گرهٔ درخت
- `lexeme` (`std::string`): نام شناسه، عملگر، مقدار ثابت یا کلمهٔ کلیدی مرتبط با گره
- `children` (`std::vector<ASTNode*>`) : لیست فرزندان گره به ترتیب منطقی
- `line`, `column` (`int`): موقعیت شروع گره در کد منبع
- `dataType` (`DataType`): نوع معنایی گره (پیش‌فرض `UNKNOWN`)

### ۳.۳. ساختار فرزندان هر نوع گره (`NodeType`)

| گره (`NodeType`) | `lexeme` | ساختار `children` |
|---|---|---|
| `Program` | `"program"` | لیست اعلان‌های سطح بالا (`VarDecl`, `ConstDecl`, `FunctionDecl`) |
| `VarDecl` | نام متغیر/آرایه | `[Type, (اختیاری) Expr یا InitList]`؛ در آرایه اندازهٔ `Literal` فرزند `Type` است |
| `ConstDecl` | نام ثابت | `[Type, Expr]` |
| `FunctionDecl` | نام تابع | `[Type (بازگشتی), ParamList, Block]` |
| `ParamList` / `Param` | `""` / نام پارامتر | در `ParamList`: گره‌های `Param`؛ در `Param`: `[Type]` |
| `Block` | `"{}"` | لیست گره‌های `BlockItem` |
| `AssignStmt` | `"="` | `[lhs, rhs]` |
| `IfStmt` | `"if"` | `[condition, thenBranch]` یا `[condition, thenBranch, elseBranch]` |
| `WhileStmt` | `"while"` | `[condition, body]` |
| `ForStmt` | `"for"` | دقیقاً ۴ فرزند ثابت: `[init, cond, post, body]` (بخش‌های حذف‌شده از نوع `Empty`) |
| `ReturnStmt` | `"return"` | `[]` یا `[Expr]` |
| `PrintStmt` | `"print"` | `[Expr]` |
| `BreakStmt` / `ContinueStmt` | `"break"` / `"continue"` | `[]` |
| `ExprStmt` | `""` | `[Expr]` (برای عبارات غیرانتسابی؛ انتساب مستقیم `AssignStmt` برمی‌گردد) |
| `BinaryExpr` | نماد عملگر (`+`, `and`, ...) | `[left, right]` (شرکت‌پذیر چپ) |
| `UnaryExpr` | عملگر پیشوندی (`-`, `!`, `not`, `++`, `--`) | `[operand]` |
| `PostfixExpr` | عملگر پسوندی (`++`, `--`) | `[primary]` |
| `Literal` / `Identifier` | متن مقدار یا شناسه | `[]` |
| `CallExpr` | نام تابع | لیست آرگومان‌ها `[arg_0, arg_1, ...]` |
| `ArrayAccess` | نام آرایه | `[indexExpr]` |
| `InitList` | `""` | لیست عبارات مقداردهی آرایه |
| `Empty` | `""` یا `"<error>"` | `[]` (جایگاه خالی در `ForStmt` یا placeholder خطای نحوی) |

---

## ۴. پیاده‌سازی Recursive Descent LL(1) (`Parser.h` و `Parser.cpp`)

### ۴.۱. پیروی دقیق از قواعد LL(1)
تمامی متدهای تجزیه در [src/Parser.cpp](../src/Parser.cpp) بر اساس مجموعه‌های `FIRST` و جدول پیش‌بینی بدون تعارض عمل می‌کنند:
- **تفکیک اعلان متغیر و تابع (`TopDeclTail`):** پس از خواندن `ValueType IDENTIFIER`، با یک توکن پیش‌نگری (`LPAREN` برای تابع و `LBRACKET` / `ASSIGN` / `SEMICOLON` برای متغیر یا آرایه) تصمیم‌گیری بدون بازگشت انجام می‌شود.
- **حذف ابهام Dangling-Else (`IfBody`):** شاخه‌های `if` و `else` فقط `Block` یا `SimpleStmt` می‌پذیرند؛ بنابراین `if` یا `while` تو در تو بدون آکولاد خطای نحوی محسوب می‌شود.
- **مقداردهی اولیه `for` (`ForInit`):** `VarDeclNoSemi` سمی‌کالن را مصرف نمی‌کند تا سمی‌کالن اول حلقه توسط `ForStmt` مصرف شود.
- **رفع ابهام انتساب و عبارت (`AssignExpr`):** `AssignExpr ::= OrExpr [ ASSIGN AssignExpr ]` با شرکت‌پذیری راست در بالاترین سطح عبارات (کمترین اولویت) قرار دارد و در `ExprStmt` به `AssignStmt` نگاشت می‌شود.
- **سلسله‌مراتب اولویت عملگرها (۸ سطح):** از پایین‌ترین به بالاترین اولویت:
  `AssignExpr` ← `OrExpr` ← `AndExpr` ← `EqExpr` ← `RelExpr` ← `AddExpr` ← `MulExpr` ← `UnaryExpr` ← `PostfixExpr` ← `Primary`.
  عملگرهای دودویی هم‌سطح از طریق متد کمکی عمومی `parseBinaryLevel` ([src/Parser.cpp](../src/Parser.cpp#L706-L717)) بدون تکرار کد و با شرکت‌پذیری چپ ساخته می‌شوند.

```mermaid
flowchart LR
    P["parse()"] --> Prog["parseProgram()"]
    Prog --> TD["parseTopDecl()"]
    TD --> CD["ConstDecl"]
    TD --> FD["FunctionDecl -> Block"]
    TD --> VD["VarDecl (Scalar / Array)"]
    FD --> Stmt["BlockItem -> Statement"]
    Stmt --> Ctrl["IfStmt / WhileStmt / ForStmt"]
    Stmt --> Simple["SimpleStmt -> Expr / Print / Return / Break / Continue"]
    Simple --> Expr["AssignExpr -> Or -> And -> Eq -> Rel -> Add -> Mul -> Unary -> Postfix -> Primary"]
```

---

## ۵. مدیریت خطاهای نحوی و بازیابی (Panic-Mode Synchronization)

در صورت بروز خطای نحوی، کلاس `Parser` اطلاعات خطا را در `SyntaxError` (`type`, `message`, `lexeme`, `line`, `column`) ثبت می‌کند و با استفاده از سه روال همگام‌سازی به تحلیل ادامه می‌دهد:
1. `synchronizeTopLevel()` ([src/Parser.cpp](../src/Parser.cpp#L132-L155)): اگر توکن فعلی خودش شروع‌کنندهٔ یک `TopDecl` معتبر نباشد، تا `;`، `}` یا شروع اعلان سطح بالای بعدی (`INT`, `FLOAT`, `BOOL`, `VOID`, `FINAL`, `END_OF_FILE`) جلو می‌رود؛ بدون آنکه اعلان صحیح بعدی را ببلعد.
2. `synchronizeBlock()` ([src/Parser.cpp](../src/Parser.cpp#L157-L185)): در سطح بلوک تا `;`، `}` یا شروع دستور/اعلان بعدی همگام می‌شود و پیشرفت مکان‌نما را تضمین می‌کند تا حلقهٔ بی‌نهایت رخ ندهد.
3. `synchronizeAfterStatementError()` ([src/Parser.cpp](../src/Parser.cpp#L187-L209)): پس از خطای سمی‌کالن یا اعلان ناقص، تا `;` پیش می‌رود و یا پیش از مرزهای ساختاری (`}`, کلمات کلیدی کنترلی و اعلان‌ها) متوقف می‌شود.

### قرارداد خروجی هنگام خطا و امنیت حافظه
- اگر برنامه بدون خطای نحوی تجزیه شود، `parser.parse()` ریشهٔ `Program` را برمی‌گرداند.
- اگر یک یا چند خطای نحوی رخ دهد، پس از پایان همگام‌سازی و ثبت تمامی خطاها در `getErrors()`، درخت جزئی به‌طور کامل با `deleteAST(root)` آزاد می‌شود و `parse()` مقدار `nullptr` برمی‌گرداند تا از نشت حافظه یا ورود AST ناقص به مرحلهٔ معنایی جلوگیری شود.

---

## ۶. راستی‌آزمایی و تست‌ها

مجموعه تست [tests/test_parser.cpp](../tests/test_parser.cpp) با کامپایلر GCC (`-std=c++14 -O2 -DNDEBUG -Wall -Wextra -Werror`) بدون هیچ هشدار یا خطایی کامپایل و اجرا شد و هر **۱۷۱ بررسی (`CHECK`)** با موفقیت عبور کردند:
- برنامهٔ خالی، متغیرهای اسکالر و آرایه (با و بدون مقداردهی اولیه `{1, 2, 3}`)، ثوابت `final`، توابع بازگشتی و چاپ با `printAST`
- حلقه‌های `while` و `for` (کامل و با بخش‌های اختیاری خالی مثل `for (;;)`), دستورات `if`/`else`، `break`، `continue`، `return`
- اولویت ۸ سطحی عملگرها، شرکت‌پذیری چپ عملگرهای حسابی/منطقی و شرکت‌پذیری راست `=`، پیشوندی `++a[0]` و پسوندی `x+++y`
- رد کردن موارد نامعتبر گرامر LL(1) (`if` تو در تو بدون `{}`، متغیر `void`، آرایه با اندازه منفی، `InitList` خالی، `++5`، `++(x)`، `final` در `for`)
- بازیابی چند خطای هم‌زمان در یک اجرا، تکرارپذیری `parse()` و مدیریت ایمن ورودی خالی یا بدون `END_OF_FILE`

### دستور ساخت و اجرای تست‌های Parser
```powershell
g++ -std=c++14 -Wall -Wextra -Werror -Iinclude src/Lexer.cpp src/AST.cpp src/Parser.cpp tests/test_parser.cpp -o tests/test_parser.exe; .\tests\test_parser.exe
```

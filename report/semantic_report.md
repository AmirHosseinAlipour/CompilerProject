# گزارش پیاده‌سازی جدول نمادها (Symbol Table) و تحلیلگر معنایی (Semantic Analyzer) زبان MiniC

## ۱. خلاصه و هدف
تحلیلگر معنایی (Semantic Analyzer) بر روی درخت نحو انتزاعی (`ASTNode*`) خروجیِ پارسر و با کمک جدول نمادها (`SymbolTable`) اجرا می‌شود. وظیفهٔ این بخش بررسی قواعد حوزه‌بندی (Scoping)، جلوگیری از تعریف دوباره و استفاده پیش از تعریف، کنترل نوع کامل (`Type Checking`) برای متغیرها، ثوابت، آرایه‌ها، عبارات، دستورات کنترلی و توابع (شامل بازگشت/Recursion)، و در نهایت حاشیه‌نویسی فیلد `dataType` روی تک‌تک گره‌های درخت برای تولید **Annotated AST** به‌عنوان خروجی نهایی فاز اول است.

---

## ۲. ساختار فایل‌ها و ماژول‌ها

| فایل | نقش و مسئولیت |
|---|---|
| [include/SemanticError.h](../include/SemanticError.h) | تعریف `enum class SemanticErrorType` (۱۲ نوع خطای معنایی)، ساختار `SemanticError` و تابع `semanticErrorTypeToString` |
| [include/Symbol.h](../include/Symbol.h) | تعریف `enum class SymbolKind` (`VARIABLE`, `CONSTANT`, `PARAMETER`, `FUNCTION`) و ساختار `Symbol` برای نگهداری اطلاعات کامل هر نماد |
| [include/SymbolTable.h](../include/SymbolTable.h) | تعریف کلاس `SymbolTable` با ساختار پشته حوزه‌ها (Stack of Scopes) |
| [src/SymbolTable.cpp](../src/SymbolTable.cpp) | پیاده‌سازی مدیریت حوزه‌ها (`enterScope`, `exitScope`, `declare`, `lookup`, `lookupCurrentScope`) |
| [include/SemanticAnalyzer.h](../include/SemanticAnalyzer.h) | تعریف کلاس `SemanticAnalyzer` با متدهای `analyze()`, `getErrors()`, `getSymbolTable()`, `getDeclaredSymbols()` |
| [src/SemanticAnalyzer.cpp](../src/SemanticAnalyzer.cpp) | پیاده‌سازی الگوریتم پیمایش AST، بررسی حوزه‌ها، کنترل نوع، تشخیص خطاهای معنایی و تولید Annotated AST |
| [tests/test_semantic.cpp](../tests/test_semantic.cpp) | مجموعه تست‌های واحد شامل تست مستقیم `SymbolTable`، تمام ۱۰ قانون بخش ۱۳ سند پروژه، Shadowing، بازگشت، آرایه، `float` و خطاهای چندگانه |

---

## ۳. ساختار جدول نمادها (`Symbol` و `SymbolTable`)

### ۳.۱. اطلاعات نگهداری‌شده در هر نماد (`Symbol.h`)
ساختار `Symbol` ([include/Symbol.h](../include/Symbol.h#L32-L59)) اطلاعات زیر را ذخیره می‌کند:
- `name`: نام شناسه یا تابع
- `dataType`: نوع پایه (`INT`, `BOOL`, `FLOAT`, `VOID`) — برای آرایه‌ها نوع عناصر آرایه و برای توابع نوع بازگشتی
- `kind`: نوع موجودیت از `SymbolKind` (`VARIABLE`, `CONSTANT`, `PARAMETER`, `FUNCTION`)
- `scopeLevel`: عمق حوزهٔ محل تعریف (`0` برای سراسری)
- `line`, `column`: موقعیت تعریف در کد منبع
- `isConst`: پرچم ثابت (`final`) برای جلوگیری از انتساب مجدد یا تغییر با `++`/`--`
- `isArray` و `arraySize`: مشخصات آرایهٔ یک‌بعدی
- `hasInitialValue` و `initialValue`: مقدار اولیهٔ ساده در صورت وجود (قابل استفاده برای بهینه‌سازی‌هایی نظیر Constant Propagation در فاز دوم)
- `paramTypes`: بردار نوع پارامترهای تابع به ترتیب تعریف

### ۳.۲. مدیریت حوزه‌های تودرتو با پشته (`SymbolTable`)
کلاس `SymbolTable` در [src/SymbolTable.cpp](../src/SymbolTable.cpp) از یک `std::vector<std::unordered_map<std::string, Symbol>>` به‌عنوان **پشتهٔ حوزه‌ها** استفاده می‌کند:
1. **حوزه سراسری (Global Scope):** هنگام ساخت و `reset()` همیشه در اندیس `0` قرار دارد و با `exitScope()` حذف نمی‌شود.
2. **ورود و خروج حوزه:** `enterScope()` یک جدول درهم‌سازی جدید روی پشته می‌گذارد و `exitScope()` بالاترین حوزه را با تمام نمادهایش حذف می‌کند.
3. **جستجوی نام (`lookup`):** از **داخلی‌ترین حوزه به سمت حوزه سراسری** جستجو می‌کند. این رفتار باعث می‌شود **Shadowing** (سایه‌انداختن متغیر محلی روی متغیر هم‌نام در حوزهٔ بیرونی) به‌طور طبیعی پشتیبانی شود.
4. **جلوگیری از تعریف دوباره (`declare`):** تنها حوزهٔ بالایی پشته (`scopes_.back()`) را بررسی می‌کند؛ اگر نام تکراری در همان حوزه باشد `false` برمی‌گرداند، ولی اگر فقط در حوزه‌های بیرونی‌تر وجود داشته باشد تعریف مجاز است (Shadowing).

#### قواعد حوزه‌بندی خاص در توابع و حلقه‌ها
- **حوزهٔ تابع و پارامترها:** در `analyzeFunctionDecl` پس از ورود به حوزهٔ تابع و ثبت پارامترها، بدنهٔ اصلی تابع (`Block`) در **همان حوزهٔ پارامتر** تحلیل می‌شود (`createNewScope = false`)؛ در نتیجه `int f(int a) { int a = 1; }` به‌درستی خطای `REDECLARATION` می‌دهد، اما اگر داخل تابع یک بلوک تو در تو `{ int a = 1; }` باز شود، آن بلوک حوزهٔ جدیدی می‌سازد و Shadowing مجاز است.
- **حوزهٔ حلقه `for`:** در `analyzeForStmt` پیش از بخش `init` یک حوزهٔ جدید ایجاد و پس از اتمام بدنه بسته می‌شود. بنابراین متغیر شمارنده مثل `for (int i = 0; ...)` در شرط، گام و بدنهٔ حلقه معتبر است و پس از حلقه از دسترس خارج می‌شود.

---

## ۴. الگوریتم و نحوهٔ انجام تحلیل معنایی

تحلیلگر معنایی یک **پیمایش بازگشتی Depth-First (ساخت‌یافته / Syntax-Directed)** بر روی گره‌های درخت AST انجام می‌دهد. در این پیمایش، اطلاعات زمینه‌ای (حوزهٔ جاری، نوع بازگشتی تابع فعلی، عمق حلقه `loopDepth_`) از بالا به پایین منتقل می‌شود و انواع عبارات (`DataType`) به‌صورت **Bottom-Up** از برگ‌ها (مانند `Literal` و `Identifier`) به سمت گره‌های پدر محاسبه و در فیلد `node->dataType` ثبت می‌گردند.

```mermaid
flowchart TD
    A["شروع analyze(root): پاکسازی جدول نمادها و خطاها"] --> B["پیمایش Program به ترتیب اعلان‌ها"]
    B --> C{"نوع TopDecl چیست؟"}
    C -- "VarDecl / ConstDecl" --> D["ابتدا تحلیل عبارت اولیه؛ سپس ثبت در SymbolTable"]
    C -- "FunctionDecl" --> E["ابتدا ثبت امضای تابع در Global؛ سپس enterScope، ثبت پارامترها و تحلیل بدنه"]
    E --> F["بررسی وجود return برای توابع غیر void؛ سپس exitScope"]
    D --> G["انواع گره‌ها در ASTNode::dataType ثبت می‌شوند"]
    F --> G
```

### ۴.۱. چرا ترتیب ثبت در `VarDecl` با `FunctionDecl` متفاوت است؟
- **در `VarDecl` و `ConstDecl`:** تحلیلگر **ابتدا** عبارت مقداردهی اولیه (`initExpr`) را تحلیل می‌کند و **سپس** متغیر را در جدول نمادها ثبت می‌نماید. اگر بنویسیم `int x = x + 1;`، هنگام بررسی `x + 1` هنوز `x` ثبت نشده است و خطای استفاده پیش از تعریف تشخیص داده می‌شود.
- **در `FunctionDecl`:** تحلیلگر **ابتدا** امضای تابع را در حوزهٔ سراسری ثبت می‌کند و **سپس** بدنهٔ تابع را تحلیل می‌نماید. به این ترتیب توابع **بازگشتی (Recursive)** مانند `fact(n - 1)` درون بدنهٔ خودشان بدون خطا پیدا می‌شوند، در حالی که استفاده از متغیرها یا توابع تعریف‌نشدهٔ بعدی همچنان به‌عنوان استفاده قبل از تعریف خطا می‌گیرد.

### ۴.۲. جلوگیری از خطاهای آبشاری (Error Cascade Suppression)
هرگاه یک زیرعبارت به خطای معنایی (مثلاً شناسهٔ تعریف‌نشده) بخورد، خطا گزارش می‌شود و نوع خروجی آن گره برابر `DataType::UNKNOWN` قرار می‌گیرد. گره‌های والد (`BinaryExpr`, `AssignStmt`, `IfStmt` و...) با دیدن `DataType::UNKNOWN` از گزارش خطاهای تکراری و بی‌معنی روی آن زیرعبارت صرف‌نظر می‌کنند و `UNKNOWN` را بالا می‌فرستند.

---

## ۵. قواعد کنترل نوع (Type Checking Rules)

### ۵.۱. قوانین سازگاری و تبدیل ضمنی (`isAssignable`)
- انواع یکسان (`INT == INT`، `BOOL == BOOL`، `FLOAT == FLOAT`) با هم سازگارند.
- **تبدیل ضمنی امن (Widening):** مقدار `INT` می‌تواند به هدف `FLOAT` انتساب داده شود یا به آرگومان/بازگشت `FLOAT` برود (مانند `float x = 5;` یا `2 + 3.5`).
- **تبدیل ممنوع (Narrowing و ناسازگار):** تبدیل `FLOAT` به `INT` (`int x = 1.5;`) و هرگونه تبدیل بین `BOOL` و انواع عددی (`bool x = 1;`, `int x = 2 < 3;`) خطای معنایی `TYPE_MISMATCH` است.
- هیچ متغیر یا عبارتی نمی‌تواند مقدار `VOID` بپذیرد یا برگرداند.

### ۵.۲. جدول قواعد عملگرها، دستورات و دسترسی‌ها

| ساختار / عملگر | شرط‌های معنایی | نوع خروجی در AST |
|---|---|---|
| `Literal` | `"true"` / `"false"` ← `BOOL`، دارای `.` ← `FLOAT`، غیر از این ← `INT` | `BOOL` / `FLOAT` / `INT` |
| `Identifier` | باید تعریف شده باشد؛ نام تابع بدون `()` و نام آرایه بدون `[i]` در عبارت غیرمجاز است | نوع نماد در `SymbolTable` |
| `ArrayAccess` (`a[i]`) | `a` باید آرایه باشد و نوع اندیس `i` حتماً `INT` باشد | نوع عناصر آرایه |
| `CallExpr` (`f(args)`) | `f` باید از نوع `FUNCTION` باشد؛ تعداد و نوع آرگومان‌ها با `paramTypes` سازگار باشد | نوع بازگشتی تابع |
| `+`, `-`, `*`, `/` (دودویی) | هر دو عملوند عددی (`INT` یا `FLOAT`) | اگر یکی `FLOAT` باشد `FLOAT`؛ وگرنه `INT` |
| `%` (باقیمانده) | هر دو عملوند حتماً `INT` | `INT` |
| `<`, `>`, `<=`, `>=` | هر دو عملوند عددی (`INT` یا `FLOAT`) | `BOOL` |
| `==`, `!=` | هر دو عددی یا هر دو `BOOL` | `BOOL` |
| `and`/`&&`, `or`/`||` | هر دو عملوند `BOOL` | `BOOL` |
| `not`/`!` (یکانی) | عملوند `BOOL` | `BOOL` |
| `+`, `-` (یکانی) | عملوند عددی (`INT` یا `FLOAT`) | هم‌نوع عملوند |
| `++`, `--` (پیشوندی و پسوندی) | عملوند باید L-Value قابل تغییر (`Identifier` یا `ArrayAccess`)، غیر `final` و عددی باشد | هم‌نوع عملوند |
| `AssignStmt` (`lhs = rhs`) | `lhs` باید L-Value قابل تغییر و غیر `final` باشد؛ `isAssignable(lhs, rhs)` برقرار باشد | نوع `lhs` |
| `IfStmt`, `WhileStmt`, `ForStmt` | عبارت شرط باید از نوع `BOOL` باشد | `VOID` |
| `BreakStmt`, `ContinueStmt` | باید داخل بدنهٔ حلقه (`loopDepth_ > 0`) باشد | `VOID` |
| `ReturnStmt` | در `void`: بدون مقدار؛ در غیر `void`: دارای مقدار سازگار با نوع تابع، و وجود حداقل یک `return` | `VOID` یا نوع مقدار برگشتی |
| `PrintStmt` | عبارت قابل چاپ باشد (غیر از `VOID` و غیر از آرایهٔ بدون اندیس) | `VOID` |

---

## ۶. مدیریت خطاهای معنایی (`SemanticError.h`)

هر خطای معنایی با ساختار `SemanticError` شامل `type` (`SemanticErrorType`)، `message`، `lexeme`، `line` و `column` ذخیره می‌شود:
- `UNDECLARED_IDENTIFIER`: استفاده از شناسه یا آرایهٔ تعریف‌نشده یا پیش از تعریف
- `UNDECLARED_FUNCTION`: فراخوانی تابع تعریف‌نشده
- `REDECLARATION`: تعریف دوبارهٔ نام در یک حوزه یا تکرار نام پارامتر
- `TYPE_MISMATCH`: ناسازگاری نوع در انتساب، عملگرها، `return`، `print` یا آرگومان تابع
- `INVALID_CONDITION_TYPE`: شرط غیر `bool` در `if`، `while` یا `for`
- `INVALID_ARRAY_ACCESS`: اندازهٔ نامعتبر آرایه (`<= 0`)، مقداردهی بیش از ظرفیت، اندیس غیر `int`، اندیس‌گذاری روی غیرآرایه یا استفاده از آرایه بدون اندیس
- `CONST_REASSIGNMENT`: انتساب یا `++`/`--` روی متغیر `final`
- `INVALID_LVALUE`: قرار گرفتن عبارت غیرقابل‌انتساب (مثل `1 + 2 = 3;` یا `5++`) در سمت چپ
- `ARGUMENT_COUNT_MISMATCH`: عدم تطابق تعداد آرگومان‌های ارسالی با پارامترهای تابع
- `INVALID_RETURN`: `return expr;` در تابع `void` یا `return;` / نبود `return` در تابع غیر `void`
- `INVALID_CONTROL_FLOW`: استفاده از `break` یا `continue` خارج از حلقه
- `NOT_CALLABLE`: فراخوانی متغیر یا ثابت به‌عنوان تابع

---

## ۷. راستی‌آزمایی و تست‌ها

مجموعه تست [tests/test_semantic.cpp](../tests/test_semantic.cpp) با کامپایلر GCC (`-std=c++14 -O2 -DNDEBUG -Wall -Wextra -Werror`) بدون هیچ هشدار یا خطایی کامپایل و اجرا شد و هر **۱۹۵ بررسی (`CHECK`)** با موفقیت عبور کردند:
- آزمون مستقیم `SymbolTable`: پشته حوزه‌ها، Shadowing، حذف نمادها در خروج و محافظت از حوزهٔ سراسری
- پوشش کامل تمام ۱۰ مثال خطای معنایی بخش ۱۳ فایل مشخصات فاز اول
- برنامهٔ کامل معتبر شامل ثوابت، متغیرهای سراسری و محلی، آرایه‌ها، ارتقای `int -> float`، توابع بازگشتی، حلقه‌های تودرتو و بررسی حاشیه‌نویسی دقیق فیلد `dataType` در **Annotated AST**
- پوشش تمام خطاهای حوزه‌بندی، آرایه، توابع، L-Value، عملگرها، `break`/`continue`، و گزارش چندین خطا در یک اجرا

### دستور ساخت و اجرای کل تست‌های فاز اول (Lexer + Parser + Semantic)
```powershell
g++ -std=c++14 -Wall -Wextra -Werror -Iinclude src/Lexer.cpp src/AST.cpp src/Parser.cpp src/SymbolTable.cpp src/SemanticAnalyzer.cpp tests/test_semantic.cpp -o tests/test_semantic.exe; .\tests\test_semantic.exe
```

# Command-line tools. Each tool is one executable target; they link the compiler
# libraries but nothing links them, so a broken tool cannot break the runtime.

add_subdirectory(tgvc)

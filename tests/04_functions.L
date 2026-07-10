// functions: params, recursion, forward reference, global access, shadowing
var base: Int = 1000;

fun add(x: Int, y: Int): Int {
    return x + y;
}

fun fib(n: Int): Int {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);   // forward-ok, same fn
}

fun withBase(x: Int): Int {
    return x + base;                  // reads global 'base'
}

fun shadow(base: Int): Int {
    return base;                      // param shadows global
}

println(add(3, 4));                   // 7
println(fib(10));                     // 55
println(withBase(23));                // 1023
println(shadow(7));                   // 7 (shadowed)
println(base);                        // 1000 (global intact)
println(add(add(1, 2), add(3, 4)));   // 10 (nested calls)

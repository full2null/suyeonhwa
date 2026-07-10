// arithmetic, precedence, truncating division, unary minus
var a: Int = 1 + 2 * 3 - 4 / 2;      // 1 + 6 - 2 = 5
println(a);
println(7 / 2);                       // 3
println(-7 / 2);                      // -3 (trunc toward zero)
println(7 / -2);                      // -3
println(2 - 3 - 4);                   // -5 (left assoc)
println(- - 5);                       // 5 (unary right assoc)
println((1 + 2) * (3 + 4));           // 21
var b: Int = 100;
b = b - 1;
b = b * 2;
println(b);                           // 198

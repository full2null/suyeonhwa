// many global variables: exercises define + lookup on a larger scope so
// the four backends must agree on ordering-independent storage.
var v01: Int = 1;
var v02: Int = 2;
var v03: Int = 3;
var v04: Int = 4;
var v05: Int = 5;
var v06: Int = 6;
var v07: Int = 7;
var v08: Int = 8;
var v09: Int = 9;
var v10: Int = 10;
var total: Int = 0;
total = v01 + v02 + v03 + v04 + v05 + v06 + v07 + v08 + v09 + v10;
println(total);                       // 55
// reassign in reverse and re-sum
v10 = 100;
v01 = 200;
total = v01 + v10;
println(total);                       // 300
println(v05);                         // 5

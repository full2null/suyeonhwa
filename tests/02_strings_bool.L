// strings, booleans, equality, short-circuit logic
var name: String = "Alice";
println(name);
name = "Bob";
println(name);
println("Alice" == "Alice");          // true
println("Alice" == "Bob");            // false
println("Alice" != "Bob");            // true

var t: Bool = true;
var f: Bool = false;
println(t && f);                      // false
println(t || f);                      // true
println(!t);                          // false
println(!f == t);                     // true  ((!f) == t)
println(1 < 2 && 2 < 3);              // true
println(1 < 2 || 5 < 3);             // true
println(true == true);               // true

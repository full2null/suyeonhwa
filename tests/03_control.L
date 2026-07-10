// if / else, while, nested control flow
var i: Int = 0;
var sum: Int = 0;
while (i < 10) {
    if (i / 2 * 2 == i) {          // even?
        sum = sum + i;
    } else {
        sum = sum - 1;
    }
    i = i + 1;
}
println(sum);                       // 20 evens(0+2+4+6+8) - 5 odds = 20 - 5 = 15

var j: Int = 3;
if (j > 5) {
    println("big");
} else {
    if (j > 1) {
        println("medium");
    } else {
        println("small");
    }
}

// while with early-ish structure
var k: Int = 0;
var product: Int = 1;
while (k < 5) {
    k = k + 1;
    product = product * k;
}
println(product);                   // 120

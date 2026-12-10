int main() {
    int a = 5;
    int b = 5;
    int c = 10;

    if (a == b) {
        println("same");
    } else {
        println("different");
    }

    if (c > b) {
        println("greater");
    }

    if (a > c) {
        println("unexpected");
    } else {
        println("else");
    }

    if (a < c) {
        println("less");
    }

    a += 1;
    a -= 1;
    a *= 2;
    a /= 2;
    println(a);
}

int main() {
    int n = -2;
    int product = -2 * 3;
    println(product);
    if (true || false && false) {
        println("precedence ok");
    }

    if (n != 0 && n <= -2 || false) {
        println(!false);
    } else {
        println(false);
    }
    if (false || n == -2) {
        println("or right evaluated");
    }

    while (n < 0 && n >= -2) {
        println(n);
        n += 1;
    }

    if (n >= 0 && !(n != 0) && n > -1) {
        println(n);
    }

    string left = "a";
    string right = "b";
    if (left != right) {
        println("strings differ");
    }
    if (false && 1 / 0 > 0) {
        println("and did not short-circuit");
    }
    if (true || 1 / 0 > 0) {
        println("or short-circuited");
    }
    return 0;
}

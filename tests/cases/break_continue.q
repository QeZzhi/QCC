int main() {
    int outer = 0;
    while (outer < 3) {
        outer += 1;
        int inner = 0;
        while (inner < 4) {
            inner += 1;
            if (inner == 2) {
                continue;
            }
            if (inner == 4) {
                break;
            }
            if (outer == 2) {
                break;
            }
            println(outer * 10 + inner);
        }
        if (outer == 2) {
            continue;
        }
        if (outer == 3) {
            break;
        }
        println(outer);
    }
    println("done");
    return 0;
}

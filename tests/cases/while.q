int main() {
    int i = 0;
    while (i < 4) {
        i += 1;
        if (i == 2) { continue; }
        if (i == 4) { break; }
        println(i);
    }
    return 0;
}

int main() {
    final int limit = 10;
    int i = 0;

    while (i < limit) {
        i++;

        if (i == 5) {
            continue;
        }

        if (i == 8) {
            break;
        }

        print i;
    }

    return 0;
}

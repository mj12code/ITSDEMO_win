#include <cstdio>

int run_from_entry(const char *image_path, const char *module_dir);

/* usage: itsdemo_win <unpacked image> <module dir with trailing \>
   The image argument is data\bin\unpacked_image.bin. load_image places it. */
int main(int argc, char **argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "usage: itsdemo_win <unpacked image> <module dir\\>\n");
        return 2;
    }
    return run_from_entry(argv[1], argv[2]);
}

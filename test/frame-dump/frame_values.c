#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    float rgb[3];
} Texel;

static int byValue(const void* a, const void* b)
{
    return memcmp(a, b, sizeof(Texel));
}

int main(int argc, char** argv)
{
    if (argc != 6)
    {
        fprintf(stderr, "usage: frame-values <frame written by the frame_dump layer> <left> <top> <width> <height>\n"
                        "prints the format, the colour space, then the mean, the lowest, the highest and the most frequent R G B of the "
                        "rectangle, as the stored channel values, and the share of its texels holding the most frequent one\n");
        return 2;
    }
    const long left = atol(argv[2]), top = atol(argv[3]), wide = atol(argv[4]), high = atol(argv[5]);
    FILE*      file = fopen(argv[1], "rb");
    if (!file)
    {
        fprintf(stderr, "frame-values: cannot open %s\n", argv[1]);
        return 1;
    }
    unsigned width = 0, height = 0;
    int      format = 0, colourSpace = 0;
    if (fscanf(file, "frame-dump %u %u %d %d", &width, &height, &format, &colourSpace) != 4 || fgetc(file) != '\n')
    {
        fprintf(stderr, "frame-values: %s does not start with the frame_dump layer's header\n", argv[1]);
        fclose(file);
        return 1;
    }
    if (left < 0 || top < 0 || wide <= 0 || high <= 0 || left + wide > (long) width || top + high > (long) height)
    {
        fprintf(stderr, "frame-values: the rectangle %ld,%ld %ldx%ld is not inside the %ux%u frame\n", left, top, wide, high, width, height);
        fclose(file);
        return 1;
    }
    const size_t count  = (size_t) wide * (size_t) high;
    Texel*       texels = malloc(count * sizeof(Texel));
    int          ok     = texels != NULL;
    const long   first  = ftell(file);
    for (long y = 0; ok && y < high; y++)
        ok = first >= 0 && fseek(file, first + (long) sizeof(Texel) * ((top + y) * (long) width + left), SEEK_SET) == 0
             && fread(texels + (size_t) y * (size_t) wide, sizeof(Texel), (size_t) wide, file) == (size_t) wide;
    fclose(file);
    if (!ok)
    {
        fprintf(stderr, "frame-values: %s ends before its %ux%u texels\n", argv[1], width, height);
        free(texels);
        return 1;
    }

    double sum[3] = {0, 0, 0};
    float  low[3], top3[3];
    memcpy(low, texels[0].rgb, sizeof(low));
    memcpy(top3, texels[0].rgb, sizeof(top3));
    for (size_t i = 0; i < count; i++)
        for (int c = 0; c < 3; c++)
        {
            const float value = texels[i].rgb[c];
            sum[c] += value;
            if (value < low[c])
                low[c] = value;
            if (value > top3[c])
                top3[c] = value;
        }
    qsort(texels, count, sizeof(Texel), byValue);
    size_t best = 0, bestRun = 0, run = 0;
    for (size_t i = 0; i < count; i++)
    {
        run = (i > 0 && byValue(&texels[i], &texels[i - 1]) == 0) ? run + 1 : 1;
        if (run > bestRun)
        {
            bestRun = run;
            best    = i;
        }
    }
    printf("%d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.4f\n", format, colourSpace, sum[0] / (double) count,
           sum[1] / (double) count, sum[2] / (double) count, low[0], low[1], low[2], top3[0], top3[1], top3[2], texels[best].rgb[0],
           texels[best].rgb[1], texels[best].rgb[2], (double) bestRun / (double) count);
    free(texels);
    return 0;
}

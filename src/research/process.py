"""Summarize one complete benchmark series and draw the graph for the report."""

import argparse
import csv
import math
import statistics
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def summarize(raw: Path):
    results = {}
    for path in sorted(raw.glob("benchmark-*.csv")):
        with path.open(newline="", encoding="utf-8") as stream:
            rows = list(csv.DictReader(stream))
        if not rows:
            raise ValueError(f"Empty benchmark: {path}")
        depth = int(rows[0]["depth"])
        fixed = {
            "workers": "1",
            "warmups": "1",
            "sample_count": "10",
            "width": "1000",
            "height": "700",
            "build": "Release",
        }
        if any(row["depth"] != str(depth) or any(row[key] != value for key, value in fixed.items()) for row in rows):
            raise ValueError(f"Unexpected benchmark configuration: {path}")
        if len(rows) != 10 or {int(row["sample"]) for row in rows} != set(range(1, 11)):
            raise ValueError(f"Missing or duplicate samples: {path}")
        samples = [float(row["elapsed_ms"]) for row in rows]
        if any(not math.isfinite(value) or value <= 0 for value in samples):
            raise ValueError(f"Invalid measurements: {path}")
        if depth in results:
            raise ValueError(f"Duplicate depth: {depth}")
        result = (min(samples), statistics.median(samples), max(samples))
        for row in rows:
            for field, value in zip(("min_ms", "median_ms", "max_ms"), result):
                if not math.isclose(float(row[field]), value, abs_tol=0.000001):
                    raise ValueError(f"Summary disagrees with sample data: {path}")
        results[depth] = result
    if set(results) != set(range(9)):
        raise ValueError("The series must contain depths 0 through 8.")
    return [(depth, *results[depth]) for depth in sorted(results)]


def plot(rows, path: Path):
    image = Image.new("RGB", (1600, 1050), "white")
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype("DejaVuSans.ttf", 36)
    tick_font = ImageFont.truetype("DejaVuSans.ttf", 31)
    left, right, top, bottom = 175, 1500, 105, 870
    maximum = max(row[3] for row in rows)
    magnitude = 10 ** math.floor(math.log10(maximum / 5))
    step = math.ceil(maximum / 5 / magnitude) * magnitude
    ceiling = math.ceil(maximum / step) * step

    def y(value):
        return bottom - (bottom - top) * value / ceiling

    def x(depth):
        return left + 45 + (right - left - 90) * depth / 8

    for i in range(round(ceiling / step) + 1):
        value = i * step
        draw.line((left, y(value), right, y(value)), fill="#dedede", width=2)
        draw.text((left - 18, y(value)), f"{value:g}", font=tick_font, fill="black", anchor="rm")
    draw.line((left, top, left, bottom, right, bottom), fill="black", width=3)
    draw.text((left, 40), "Время генерации кадра, мс", font=font, fill="black")
    draw.text(((left + right) / 2, 980), "Глубина трассировки", font=font, fill="black", anchor="mm")
    draw.line([(x(depth), y(median)) for depth, _, median, _ in rows], fill="#17619a", width=5)
    for depth, minimum, median, maximum in rows:
        cx = x(depth)
        draw.line((cx, y(maximum), cx, y(minimum)), fill="#555555", width=3)
        for value in (minimum, maximum):
            draw.line((cx - 12, y(value), cx + 12, y(value)), fill="#555555", width=3)
        draw.ellipse((cx - 8, y(median) - 8, cx + 8, y(median) + 8), fill="#17619a")
        draw.text((cx, bottom + 22), str(depth), font=tick_font, fill="black", anchor="mt")
    draw.line((1040, 57, 1090, 57), fill="#17619a", width=5)
    draw.text((1110, 57), "Медиана и диапазон", font=tick_font, fill="black", anchor="lm")
    image.save(path, dpi=(200, 200))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    rows = summarize(args.raw)
    args.output.mkdir(parents=True, exist_ok=True)
    plot(rows, args.output / "results.png")
    with (args.output / "results.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["depth", "min_ms", "median_ms", "max_ms"])
        writer.writerows((depth, *(f"{value:.3f}" for value in values)) for depth, *values in rows)


if __name__ == "__main__":
    main()

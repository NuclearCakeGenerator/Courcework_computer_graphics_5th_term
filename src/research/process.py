"""Summarize one complete benchmark series and draw the graph for the report."""

import argparse
import csv
import math
import shutil
import statistics
from pathlib import Path

import cairo


def summarize(raw: Path):
    results = {}
    configuration = None
    configuration_fields = (
        "workers", "warmups", "sample_count", "width", "height",
        "slices_per_worker", "build", "compiler", "os", "cpu_arch", "logical_cpus",
    )
    for path in sorted(raw.glob("benchmark-*.csv")):
        with path.open(newline="", encoding="utf-8") as stream:
            rows = list(csv.DictReader(stream))
        if not rows:
            raise ValueError(f"Empty benchmark: {path}")
        depth = int(rows[0]["depth"])
        fixed = {key: rows[0][key] for key in configuration_fields}
        if configuration is None:
            configuration = fixed
        elif fixed != configuration:
            raise ValueError(f"Inconsistent benchmark configuration: {path}")
        if any(row["depth"] != str(depth) or any(row[key] != value for key, value in fixed.items()) for row in rows):
            raise ValueError(f"Unexpected benchmark configuration: {path}")
        sample_count = int(fixed["sample_count"])
        if sample_count < 1 or len(rows) != sample_count or {int(row["sample"]) for row in rows} != set(range(1, sample_count + 1)):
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


def draw_plot(rows, surface):
    context = cairo.Context(surface)
    context.set_source_rgb(1, 1, 1)
    context.paint()
    context.select_font_face("DejaVu Sans")
    left, right, top, bottom = 175, 1500, 105, 870
    maximum = max(row[3] for row in rows)
    magnitude = 10 ** math.floor(math.log10(maximum / 5))
    step = math.ceil(maximum / 5 / magnitude) * magnitude
    ceiling = math.ceil(maximum / step) * step

    def y(value):
        return bottom - (bottom - top) * value / ceiling

    def x(depth):
        return left + 45 + (right - left - 90) * depth / 8

    def line(points, color, width):
        context.set_source_rgb(*color)
        context.set_line_width(width)
        context.move_to(*points[0])
        for point in points[1:]:
            context.line_to(*point)
        context.stroke()

    def text(px, py, label, size=31, align="left"):
        context.set_source_rgb(0, 0, 0)
        context.set_font_size(size)
        extents = context.text_extents(label)
        if align == "center":
            px -= extents.width / 2 + extents.x_bearing
        elif align == "right":
            px -= extents.width + extents.x_bearing
        context.move_to(px, py)
        context.show_text(label)

    black = (0, 0, 0)
    blue = (0.09, 0.38, 0.60)
    gray = (0.33, 0.33, 0.33)
    for i in range(round(ceiling / step) + 1):
        value = i * step
        line([(left, y(value)), (right, y(value))], (0.87, 0.87, 0.87), 2)
        text(left - 18, y(value) + 10, f"{value:g}", align="right")

    line([(left, top), (left, bottom), (right, bottom)], black, 3)
    text(left, 73, "Время генерации кадра, мс", 36)
    text((left + right) / 2, 995, "Глубина трассировки", 36, "center")
    line([(x(depth), y(median)) for depth, _, median, _ in rows], blue, 5)

    for depth, minimum, median, maximum in rows:
        cx = x(depth)
        line([(cx, y(maximum)), (cx, y(minimum))], gray, 3)
        for value in (minimum, maximum):
            line([(cx - 12, y(value)), (cx + 12, y(value))], gray, 3)
        context.set_source_rgb(*blue)
        context.arc(cx, y(median), 8, 0, 2 * math.pi)
        context.fill()
        text(cx, bottom + 45, str(depth), align="center")

    line([(1040, 57), (1090, 57)], blue, 5)
    text(1110, 68, "Медиана и диапазон")
    surface.finish()


def plot(rows, output: Path):
    draw_plot(rows, cairo.SVGSurface(str(output / "results.svg"), 1600, 1050))
    # pdfLaTeX consumes the same vector drawing in PDF format.
    draw_plot(rows, cairo.PDFSurface(str(output / "results.pdf"), 1600, 1050))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path, nargs="?", default=Path("benchmark_raw"))
    parser.add_argument("output", type=Path, nargs="?", default=Path("document/research"))
    args = parser.parse_args()
    rows = summarize(args.raw)
    args.output.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(args.raw / "scene.png", args.output / "scene.png")
    plot(rows, args.output)
    with (args.output / "results.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["depth", "min_ms", "median_ms", "max_ms"])
        writer.writerows((depth, *(f"{value:.3f}" for value in values)) for depth, *values in rows)


if __name__ == "__main__":
    main()

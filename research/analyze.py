"""Validate the complete measurement series and rebuild its table and one graph."""
import csv
import json
import math
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator

ROOT = Path(__file__).resolve().parent
REPORT = ROOT.parent / "report"
GENERATED = REPORT / "generated"
FIGURES = REPORT / "figures" / "research"
OBJECTS = (8, 16, 32, 64, 128)
LIGHTS = (1, 2, 4, 8)


def russian(value, digits=1):
    return f"{value:.{digits}f}".replace(".", ",")


def main():
    with (ROOT / "raw.csv").open(encoding="utf-8-sig", newline="") as stream:
        raw = list(csv.DictReader(stream))
    if len(raw) != 200:
        raise ValueError(f"Expected 200 completed measurements, found {len(raw)}")
    groups = defaultdict(list)
    seen = set()
    power = set()
    for row in raw:
        n, l, round_id, order = (int(row[k]) for k in ("objects", "lights", "round", "order"))
        elapsed = float(row["milliseconds"])
        if n not in OBJECTS or l not in LIGHTS or not 1 <= round_id <= 10 or not 1 <= order <= 20:
            raise ValueError(f"Invalid case: {row}")
        if (round_id, order) in seen or int(row["triangles"]) != n * 12:
            raise ValueError(f"Duplicate measurement or wrong geometry: {row}")
        seen.add((round_id, order))
        if not math.isfinite(elapsed) or elapsed <= 0:
            raise ValueError(f"Invalid elapsed time: {row}")
        power.update((int(row["ac_before"]), int(row["ac_after"])))
        groups[n, l].append(row)
    summary = []
    medians = {}
    for n in OBJECTS:
        for l in LIGHTS:
            rows = groups[n, l]
            if len(rows) != 10 or {int(r["round"]) for r in rows} != set(range(1, 11)):
                raise ValueError(f"Incomplete case {n}, {l}")
            if len({r["pixel_hash"] for r in rows}) != 1:
                raise ValueError(f"Pixel hashes differ in case {n}, {l}")
            values = [float(r["milliseconds"]) for r in rows]
            q1, _, q3 = statistics.quantiles(values, n=4, method="inclusive")
            median = statistics.median(values)
            medians[n, l] = median
            summary.append(dict(objects=n, lights=l, triangles=12*n, measurements=10,
                                median_ms=median, min_ms=min(values), max_ms=max(values),
                                q1_ms=q1, q3_ms=q3, pixel_hash=rows[0]["pixel_hash"]))
    with (ROOT / "summary.csv").open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)
    GENERATED.mkdir(parents=True, exist_ok=True)
    FIGURES.mkdir(parents=True, exist_ok=True)
    table = [str(n) + " & " + " & ".join(russian(medians[n, l]) for l in LIGHTS)
             + r" \\\hline" for n in OBJECTS]
    table_header = r"""\begin{tabular}{|c|c|c|c|c|}
\hline
Количество & \multicolumn{4}{c|}{Количество прожекторов $L$} \\\cline{2-5}
предметов $N$ & 1 & 2 & 4 & 8 \\\hline
"""
    (GENERATED / "research-table.tex").write_text(
        table_header + "\n".join(table) + "\n" + r"\end{tabular}" + "\n", encoding="utf-8")
    if power == {0}:
        environment = ("В начале и конце каждого измерения зафиксировано питание от батареи. "
                       "На время серии стенд запрещает автоматический переход системы в сон; "
                       "настройки производительности Windows не изменяются.")
    elif power == {1}:
        environment = ("В начале и конце каждого измерения зафиксировано питание от сети. "
                       "На время серии стенд запрещает автоматический переход системы в сон; "
                       "настройки производительности Windows не изменяются.")
    else:
        environment = ("В серии зафиксированы разные состояния питания компьютера. "
                       "На время серии стенд запрещает автоматический переход системы в сон. "
                       "Состояние питания записано для каждого измерения; абсолютное время "
                       "следует рассматривать с учётом этого ограничения.")
    (GENERATED / "research-environment.tex").write_text(environment + "\n", encoding="utf-8")
    ratio_n = medians[128, 1] / medians[8, 1]
    ratio_l = medians[128, 8] / medians[128, 1]
    largest = next(r for r in summary if r["objects"] == 128 and r["lights"] == 8)
    text = (f"При одном прожекторе увеличение числа предметов с 8 до 128 увеличило медиану "
            f"времени с {russian(medians[8, 1])} до {russian(medians[128, 1])} мс, "
            f"то есть в {russian(ratio_n)} раза. При 128 предметах увеличение числа "
            f"прожекторов с одного до восьми увеличило медиану с {russian(medians[128, 1])} "
            f"до {russian(medians[128, 8])} мс, то есть в {russian(ratio_l)} раза.\n\n"
            f"Для сочетания 128 предметов и восьми прожекторов отдельные значения составили "
            f"от {russian(largest['min_ms'])} до {russian(largest['max_ms'])} мс. "
            "Разброс сохраняется и при неизменной сцене, поэтому результаты приведены "
            "по медианам, а не по одному запуску. Контрольные суммы результатов всех "
            "повторов совпали с предварительными расчётами соответствующих сцен.\n")
    (GENERATED / "research-results.tex").write_text(text, encoding="utf-8")
    conclusion = ("В проверенных сценах время расчёта возрастает как с количеством предметов, "
                  "так и с количеством прожекторов. "
                  f"Медиана для 128 предметов и восьми источников составила "
                  f"{russian(medians[128, 8] / 1000, 2)} с при разрешении "
                  "$640\\times360$ пикселей.\n")
    (GENERATED / "research-conclusion.tex").write_text(conclusion, encoding="utf-8")
    final = (f"Для проверенной сцены из 128 предметов при восьми прожекторах медиана "
             f"времени составила {russian(medians[128, 8] / 1000, 2)} с при разрешении "
             "$640\\times360$ пикселей; добавление предметов и источников увеличивало "
             "время расчёта.\n")
    (GENERATED / "final-research-result.tex").write_text(final, encoding="utf-8")
    plt.rcParams.update({"font.family": "Times New Roman", "font.size": 12,
                         "pdf.fonttype": 42, "ps.fonttype": 42})
    fig, axis = plt.subplots(figsize=(7.1, 4.65), layout="constrained")
    for l, color, marker, style in zip(LIGHTS, ("0.0", "0.28", "0.46", "0.62"),
                                      ("o", "s", "^", "D"), ("-", "--", "-.", ":")):
        label = f"{l} " + ("прожектор" if l == 1 else "прожектора" if l < 5 else "прожекторов")
        axis.plot(OBJECTS, [medians[n, l] for n in OBJECTS], color=color, marker=marker,
                  linestyle=style, linewidth=1.6, markersize=5, label=label)
    axis.set(xlabel="Количество предметов", ylabel="Время расчёта, мс", xticks=OBJECTS,
             xlim=(3, 133), ylim=(0, None))
    axis.yaxis.set_major_locator(MaxNLocator(nbins=7, integer=True))
    axis.grid(color="0.85", linewidth=0.6)
    axis.set_axisbelow(True)
    axis.legend(loc="upper left", framealpha=1, edgecolor="0.6")
    fig.savefig(FIGURES / "render-time.pdf", metadata={"Title": "Время расчёта изображения сцены"})
    fig.savefig(FIGURES / "render-time.png", dpi=200)
    plt.close(fig)
    validation = dict(measurements=len(raw), cases=len(summary), repeats=10,
                      pixel_hashes_stable=True, all_rows_used=True,
                      power_states=sorted(power), object_ratio_1light=ratio_n,
                      light_ratio_128objects=ratio_l,
                      max_seconds_median=medians[128, 8]/1000)
    (ROOT / "validation.json").write_text(json.dumps(validation, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(validation, indent=2))


if __name__ == "__main__":
    main()

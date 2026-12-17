import argparse
import pathlib
import re
import sys

STATS_LINE = re.compile(r"^stats (\S+)(?: (.*))?$")


def read_text(path):
	data = pathlib.Path(path).read_bytes()
	if data.startswith(b"\xff\xfe") or (len(data) > 1 and data[1:2] == b"\x00"):
		return data.decode("utf-16-le", errors="replace").lstrip("﻿")
	return data.decode("utf-8", errors="replace")


def parse_stats(text):
	stats = {"header": {}, "blocks": {}, "types": {}, "assets": None, "other": 0, "temp_alias": 0, "zone": None}
	for line in text.splitlines():
		match = STATS_LINE.match(line.strip())
		if not match:
			continue
		key, rest = match.group(1), (match.group(2) or "").split()
		if key == "zone":
			stats["zone"] = rest[0]
		elif key == "header" and rest[0] == "block":
			stats["blocks"][int(rest[1])] = int(rest[2], 0)
		elif key == "header":
			stats["header"][rest[0]] = int(rest[1], 0)
		elif key == "assets":
			stats["assets"] = int(rest[0])
		elif key == "other":
			stats["other"] = int(rest[0])
		elif key == "temp_alias":
			stats["temp_alias"] = int(rest[0])
		elif key == "type":
			stats["types"][rest[0]] = {"count": int(rest[1]), "bytes": int(rest[2]), "offsets": int(rest[3])}
	if stats["assets"] is None:
		raise ValueError("no 'stats' lines found. Run verifyzone with -stats")
	return stats


def percent(stock, built):
	return 0.0 if stock == built else (100.0 if not stock else (built - stock) * 100.0 / stock)


def compare(stock, built, tolerance):
	rows = []

	def header_row(name, stock_value, built_value):
		change = percent(stock_value, built_value)
		flag = ""
		if built_value < stock_value:
			flag = "SMALLER"
		elif abs(change) > tolerance:
			flag = "OFF"
		rows.append(("header", name, f"0x{stock_value:X}", f"0x{built_value:X}", f"{change:+.2f}%", flag))

	for name in sorted(set(stock["header"]) | set(built["header"])):
		header_row(name, stock["header"].get(name, 0), built["header"].get(name, 0))
	for index in sorted(set(stock["blocks"]) | set(built["blocks"])):
		header_row(f"block {index}", stock["blocks"].get(index, 0), built["blocks"].get(index, 0))

	asset_flag = "" if stock["assets"] == built["assets"] else "COUNT"
	rows.append(("zone", "assets", str(stock["assets"]), str(built["assets"]), f"{built['assets'] - stock['assets']:+d}", asset_flag))
	if built["temp_alias"]:
		rows.append(("zone", "temp_alias", str(stock["temp_alias"]), str(built["temp_alias"]), "", "ALIAS"))

	types = []
	for name in sorted(set(stock["types"]) | set(built["types"])):
		s = stock["types"].get(name)
		b = built["types"].get(name)
		if not s:
			types.append((name, None, b, "EXTRA"))
			continue
		if not b:
			types.append((name, s, None, "MISSING"))
			continue
		flags = []
		if b["bytes"] < s["bytes"]:
			flags.append("LOW")
		if b["count"] != s["count"]:
			flags.append("COUNT")
		if b["offsets"] > s["offsets"]:
			flags.append("SHARE")
		types.append((name, s, b, " ".join(flags)))
	return rows, types


def format_report(stock, built, rows, types, show_all):
	lines = [f"stock {stock['zone']}  built {built['zone']}", ""]
	lines.append(f"{'field':<22}{'stock':>14}{'built':>14}{'change':>10}  flag")
	for _, name, s, b, change, flag in rows:
		if show_all or flag or name in ("size", "walk", "assets"):
			lines.append(f"{name:<22}{s:>14}{b:>14}{change:>10}  {flag}")
	lines.append("")
	lines.append(f"{'type':<28}{'count':>8}{'stock bytes':>14}{'built bytes':>14}{'delta':>13}{'offs s/b':>13}  flag")

	def delta(item):
		name, s, b, _ = item
		return abs((b["bytes"] if b else 0) - (s["bytes"] if s else 0))

	for name, s, b, flag in sorted(types, key=delta, reverse=True):
		if not show_all and not flag:
			continue
		count = (b or s)["count"]
		sb = s["bytes"] if s else 0
		bb = b["bytes"] if b else 0
		offsets = f"{s['offsets'] if s else '-'}/{b['offsets'] if b else '-'}"
		lines.append(f"{name:<28}{count:>8}{sb:>14}{bb:>14}{bb - sb:>+13}{offsets:>13}  {flag}")
	return "\n".join(lines)


def main():
	parser = argparse.ArgumentParser(description="Compare the 'verifyzone <zone> -stats' output of a stock zone and a built zone.")
	parser.add_argument("stock", help="log file of verifyzone -stats on the stock zone")
	parser.add_argument("built", help="log file of verifyzone -stats on the built zone")
	parser.add_argument("--tolerance", type=float, default=5.0, help="flag a header field that differs by more than this percent")
	parser.add_argument("--all", action="store_true", help="print rows without a flag too")
	args = parser.parse_args()
	sys.stdout.reconfigure(encoding="utf-8")

	stock = parse_stats(read_text(args.stock))
	built = parse_stats(read_text(args.built))
	rows, types = compare(stock, built, args.tolerance)
	print(format_report(stock, built, rows, types, args.all))
	flagged = any(r[5] for r in rows) or any(t[3] for t in types)
	print("\nresult:", "FLAGGED" if flagged else "PASS")
	sys.exit(1 if flagged else 0)


if __name__ == "__main__":
	main()

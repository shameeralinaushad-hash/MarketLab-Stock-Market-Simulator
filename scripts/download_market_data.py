#!/usr/bin/env python3
"""Download real daily historical closes for the MarketLab sample universe.

Install: python -m pip install yfinance pandas
Run from repository root: python scripts/download_market_data.py
The C++ application starts this script on demand from Settings ("Download latest
data") and reloads the staged prices.csv/manifest.txt after validation.
"""
from __future__ import annotations

import argparse
import csv
import datetime as dt
import math
from pathlib import Path
import sys

import pandas as pd
import yfinance as yf

TICKERS = [
    # Keep this list in sync with data/market/instruments.csv.
    "AAPL", "MSFT", "NVDA", "GOOGL", "AMZN",
    "TSLA", "JPM", "XOM", "JNJ", "WMT",
    "META", "AMD", "ORCL", "CRM", "NFLX",
    "DIS", "BAC", "GS", "V", "UNH",
    "PFE", "KO", "PG", "HD", "CAT",
    "^IXIC", "^GSPC", "^DJI",
    "GC=F", "SI=F", "CL=F",
]

def extract_close(data: pd.DataFrame, ticker: str) -> pd.Series:
    """Handle yfinance multi-index and single-ticker column layouts."""
    if data is None or data.empty:
        return pd.Series(dtype="float64")
    if isinstance(data.columns, pd.MultiIndex):
        # group_by='ticker' usually yields (ticker, field); tolerate reversed order.
        if ticker in data.columns.get_level_values(0):
            frame = data[ticker]
        elif ticker in data.columns.get_level_values(-1):
            frame = data.xs(ticker, axis=1, level=-1)
        else:
            return pd.Series(dtype="float64")
        if "Close" not in frame.columns:
            return pd.Series(dtype="float64")
        return frame["Close"].dropna()
    if "Close" in data.columns:
        return data["Close"].dropna()
    return pd.Series(dtype="float64")

def download_one(ticker: str, period: str) -> pd.Series:
    """Fallback download for a single ticker when the batch result is empty."""
    data = yf.download(
        tickers=ticker,
        period=period,
        interval="1d",
        auto_adjust=True,
        progress=False,
        threads=False,
    )
    return extract_close(data, ticker)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--period", default="6mo", help="yfinance period, default: 6mo")
    parser.add_argument("--output-dir", default="data/market")
    parser.add_argument("--minimum-rows", type=int, default=90)
    args = parser.parse_args()

    out_dir = Path(args.output_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    try:
        downloaded = yf.download(
            tickers=TICKERS,
            period=args.period,
            interval="1d",
            auto_adjust=True,
            progress=False,
            group_by="ticker",
            threads=True,
        )
    except Exception as exc:  # network, DNS, HTTP or yfinance API failure
        print(f"ERROR: market data download failed: {exc}", file=sys.stderr)
        print("No prices.csv was written. Check your network connection and try again.", file=sys.stderr)
        return 1

    records: list[tuple[str, str, float]] = []
    summaries: list[str] = []
    failures: list[str] = []

    for ticker in TICKERS:
        close = extract_close(downloaded, ticker)
        close = close[~close.index.isna()].sort_index()

        if close.empty:
            # A ticker can be dropped from a batch response; ask for it alone
            # once before declaring the dataset incomplete.
            print(f"  {ticker}: no rows in the batch response, retrying individually", file=sys.stderr)
            try:
                close = download_one(ticker, args.period)
            except Exception as exc:
                print(f"  {ticker}: individual download failed: {exc}", file=sys.stderr)
                close = pd.Series(dtype="float64")
            close = close[~close.index.isna()].sort_index()

        valid = []
        for date, value in close.items():
            try:
                price = float(value)
            except (TypeError, ValueError):
                continue
            if not math.isfinite(price) or price <= 0:
                continue
            date_text = pd.Timestamp(date).date().isoformat()
            valid.append((date_text, price))

        if len(valid) < args.minimum_rows:
            failures.append(f"{ticker}: only {len(valid)} valid rows")
            continue

        for date_text, price in valid:
            records.append((ticker, date_text, price))
        summaries.append(
            f"{ticker}: {len(valid)} rows, {valid[0][0]} through {valid[-1][0]}"
        )

    if failures:
        print("ERROR: market data validation failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        print("No production prices.csv was written.", file=sys.stderr)
        return 1

    records.sort(key=lambda row: (row[0], row[1]))
    prices_path = out_dir / "prices.csv"
    with prices_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["symbol", "date", "close"])
        for symbol, date_text, price in records:
            writer.writerow([symbol, date_text, f"{price:.6f}"])

    retrieval_time = dt.datetime.now(dt.timezone.utc).isoformat()
    manifest_path = out_dir / "manifest.txt"
    with manifest_path.open("w", encoding="utf-8") as f:
        f.write("status=DOWNLOADED\n")
        f.write("provider=Yahoo Finance via yfinance\n")
        f.write(f"retrieved_at_utc={retrieval_time}\n")
        f.write(f"yfinance_version={getattr(yf, '__version__', 'unknown')}\n")
        f.write(f"period={args.period}\n")
        f.write("interval=1d\n")
        f.write(f"instrument_count={len(summaries)}\n")
        f.write(f"observation_count={len(records)}\n")
        f.write(f"tickers={','.join(TICKERS)}\n")
        f.write("price_field=Close with auto_adjust=True\n")
        f.write("prices_are_live=false\n")
        f.write("usage_note=yfinance is not affiliated with Yahoo; review Yahoo terms and redistribution rights.\n")
        f.write("instrument_summary:\n")
        for line in summaries:
            f.write(f"  {line}\n")

    print(f"Wrote {len(records)} observations to {prices_path}")
    print(f"Wrote provenance to {manifest_path}")
    for line in summaries:
        print(line)
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

import argparse
import asyncio
import csv
import struct
import time
from collections import OrderedDict
from pathlib import Path

try:
    from bleak import BleakClient, BleakScanner
except ImportError as exc:
    raise SystemExit("Missing dependency: run `python -m pip install bleak` first.") from exc


DEVICE_NAME = "TennisIMU"
SERVICE_UUID = "0000fe40-cc7a-482a-984a-7f2ed5b3e58f"
NOTIFY_UUID = "0000fe42-8e22-4541-9d4c-21edae82ed19"
PACKET = struct.Struct("<IHhhhhhhH")
FLAG_SENSOR_UPPER_ARM = 0x0002
PAIR_CACHE_LIMIT = 32
SINGLE_RAW_HEADER = [
    "pc_time_s",
    "t_ms",
    "seq",
    "ax_mg",
    "ay_mg",
    "az_mg",
    "gx_dps",
    "gy_dps",
    "gz_dps",
    "flags",
]
AXIS_FIELDS = {
    "accel": ("ax_mg", "ay_mg", "az_mg"),
    "gyro": ("gx_dps", "gy_dps", "gz_dps"),
    "all": ("ax_mg", "ay_mg", "az_mg", "gx_dps", "gy_dps", "gz_dps"),
}


async def find_device(name: str, timeout_s: float):
    print(f"Scanning for {name} ...")
    found = await BleakScanner.discover(timeout=timeout_s, return_adv=True)

    exact_match = None
    fuzzy_match = None
    uuid_match = None
    rows = []
    target = name.lower()
    target_uuid = SERVICE_UUID.lower()

    for device, adv in found.values():
        names = [n for n in (device.name, adv.local_name) if n]
        display_name = adv.local_name or device.name or "(no name)"
        service_uuids = [u.lower() for u in adv.service_uuids]
        manufacturer = ",".join(f"0x{k:04X}:{v.hex()}" for k, v in adv.manufacturer_data.items())
        rows.append((display_name, device.address, adv.rssi, service_uuids, manufacturer))

        if any(n.lower() == target for n in names):
            exact_match = device
        elif any(target in n.lower() for n in names):
            fuzzy_match = device
        elif target_uuid in service_uuids:
            uuid_match = device

    if exact_match is not None:
        return exact_match
    if fuzzy_match is not None:
        return fuzzy_match
    if uuid_match is not None:
        return uuid_match

    if rows:
        print("Nearby BLE devices:")
        for display_name, address, rssi, service_uuids, manufacturer in sorted(rows):
            extras = []
            if service_uuids:
                extras.append("svc=" + ",".join(service_uuids))
            if manufacturer:
                extras.append("mfg=" + manufacturer)
            extra_text = " " + " ".join(extras) if extras else ""
            print(f"  {display_name:24s} {address:20s} rssi={rssi}")
            if extra_text:
                print(f"    {extra_text}")
    else:
        print("No BLE advertisements were seen.")

    return None


def packet_to_sample(data: bytearray):
    t_ms, seq, ax, ay, az, gx, gy, gz, flags = PACKET.unpack(data)
    return {
        "t_ms": t_ms,
        "seq": seq,
        "ax_mg": ax,
        "ay_mg": ay,
        "az_mg": az,
        "gx_dps": gx,
        "gy_dps": gy,
        "gz_dps": gz,
        "flags": flags,
    }


def dual_fields(axes: str, features: str):
    axes_fields = AXIS_FIELDS[axes]
    fields = []
    if features in ("sensors", "both"):
        fields.extend(f"wrist_{field}" for field in axes_fields)
        fields.extend(f"upper_{field}" for field in axes_fields)
    if features in ("relative", "both"):
        fields.extend(f"rel_{field}" for field in axes_fields)
    return tuple(fields)


def pair_to_sample(wrist, upper):
    sample = {
        "t_ms": wrist["t_ms"],
        "seq": wrist["seq"],
        "wrist_flags": wrist["flags"],
        "upper_flags": upper["flags"],
    }
    for field in AXIS_FIELDS["all"]:
        wrist_value = wrist[field]
        upper_value = upper[field]
        sample[f"wrist_{field}"] = wrist_value
        sample[f"upper_{field}"] = upper_value
        sample[f"rel_{field}"] = wrist_value - upper_value
    return sample


def dual_raw_header():
    return [
        "pc_time_s",
        "t_ms",
        "seq",
        *dual_fields("all", "both"),
        "wrist_flags",
        "upper_flags",
    ]


def make_window_header(window_size: int, fields, label_column: bool):
    header = []
    if label_column:
        header.append("label")
    for index in range(window_size):
        for field in fields:
            header.append(f"{field}_{index:03d}")
    return header


def make_window_row(samples, fields, label, label_column: bool):
    row = []
    if label_column:
        row.append(label)
    for sample in samples:
        for field in fields:
            row.append(sample[field])
    return row


async def collect(args):
    if args.address:
        device = await BleakScanner.find_device_by_address(args.address, timeout=args.scan_timeout)
    else:
        device = await find_device(args.name, args.scan_timeout)

    if device is None:
        raise SystemExit(f"Could not find BLE device named {args.name}.")

    out_path = Path(args.output)
    out_path.parent.mkdir(parents=True, exist_ok=True)

    sample_count = 0
    packet_count = 0
    row_count = 0
    started = time.time()
    if args.sensor_mode == "dual":
        fields = dual_fields(args.axes, args.features)
    else:
        fields = AXIS_FIELDS[args.axes]
    window = []
    pending_pairs = OrderedDict()
    stride = args.stride or args.window_size

    delimiter = {
        "comma": ",",
        "space": " ",
        "semicolon": ";",
    }[args.delimiter]

    with out_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f, delimiter=delimiter)

        if args.format == "raw":
            if args.sensor_mode == "dual":
                writer.writerow(dual_raw_header())
                print("CSV mode: paired dual-IMU raw samples")
            else:
                writer.writerow(SINGLE_RAW_HEADER)
                print("CSV mode: raw samples, one notification per row")
        else:
            if args.header:
                writer.writerow(make_window_header(args.window_size, fields, args.label_column))
            print(
                "CSV mode: window rows, "
                f"window_size={args.window_size}, stride={stride}, "
                f"sensor_mode={args.sensor_mode}, axes={args.axes}, "
                f"features={args.features}, delimiter={args.delimiter}"
            )

        def record_sample(sample):
            nonlocal sample_count, row_count
            sample_count += 1

            if args.format == "raw":
                if args.sensor_mode == "dual":
                    writer.writerow(
                        [
                            time.time(),
                            sample["t_ms"],
                            sample["seq"],
                            *(sample[field] for field in dual_fields("all", "both")),
                            sample["wrist_flags"],
                            sample["upper_flags"],
                        ]
                    )
                else:
                    writer.writerow(
                        [
                            time.time(),
                            sample["t_ms"],
                            sample["seq"],
                            *(sample[field] for field in AXIS_FIELDS["all"]),
                            sample["flags"],
                        ]
                    )
                row_count += 1
            else:
                window.append(sample)
                while len(window) >= args.window_size:
                    writer.writerow(
                        make_window_row(
                            window[: args.window_size],
                            fields,
                            args.label,
                            args.label_column,
                        )
                    )
                    row_count += 1
                    del window[:stride]

            if sample_count % 50 == 0:
                if args.sensor_mode == "dual":
                    print(
                        f"pairs={sample_count:6d} rows={row_count:4d} "
                        f"seq={sample['seq']:5d} "
                        f"wrist_a=({sample['wrist_ax_mg']:5d},"
                        f"{sample['wrist_ay_mg']:5d},{sample['wrist_az_mg']:5d})mg "
                        f"upper_a=({sample['upper_ax_mg']:5d},"
                        f"{sample['upper_ay_mg']:5d},{sample['upper_az_mg']:5d})mg"
                    )
                else:
                    print(
                        f"samples={sample_count:6d} rows={row_count:4d} "
                        f"seq={sample['seq']:5d} "
                        f"a=({sample['ax_mg']:5d},{sample['ay_mg']:5d},"
                        f"{sample['az_mg']:5d})mg "
                        f"g=({sample['gx_dps']:4d},{sample['gy_dps']:4d},"
                        f"{sample['gz_dps']:4d})dps "
                        f"flags=0x{sample['flags']:04X}"
                    )

        def on_notify(_, data: bytearray):
            nonlocal packet_count
            if len(data) != PACKET.size:
                print(f"Unexpected packet length: {len(data)}")
                return

            packet_count += 1
            packet = packet_to_sample(data)

            if args.sensor_mode == "single":
                record_sample(packet)
                return

            sequence = packet["seq"]
            location = "upper" if packet["flags"] & FLAG_SENSOR_UPPER_ARM else "wrist"
            pair = pending_pairs.setdefault(sequence, {})
            pair[location] = packet

            if "wrist" in pair and "upper" in pair:
                record_sample(pair_to_sample(pair["wrist"], pair["upper"]))
                del pending_pairs[sequence]

            while len(pending_pairs) > PAIR_CACHE_LIMIT:
                dropped_sequence, _ = pending_pairs.popitem(last=False)
                print(f"Dropped incomplete IMU pair seq={dropped_sequence}")

        async with BleakClient(device) as client:
            print(f"Connected: {device.address}")
            await client.start_notify(args.uuid, on_notify)
            print(f"Recording to {out_path}")
            try:
                while True:
                    if args.target_lines and row_count >= args.target_lines:
                        break
                    if args.duration > 0 and (time.time() - started) >= args.duration:
                        break
                    await asyncio.sleep(0.2)
            finally:
                await client.stop_notify(args.uuid)

    if args.sensor_mode == "dual":
        print(
            f"Saved {row_count} CSV rows from {sample_count} paired samples "
            f"({packet_count} BLE packets) to {out_path}"
        )
    else:
        print(f"Saved {row_count} CSV rows from {sample_count} samples to {out_path}")


def main():
    parser = argparse.ArgumentParser(description="Collect TennisIMU BLE notifications to CSV.")
    parser.add_argument("--name", default=DEVICE_NAME, help="BLE device name")
    parser.add_argument("--uuid", default=NOTIFY_UUID, help="Notify characteristic UUID")
    parser.add_argument("--address", help="Connect to a specific BLE address instead of scanning by name")
    parser.add_argument("--output", default="data/tennis_imu.csv", help="CSV output path")
    parser.add_argument("--duration", type=float, default=60.0, help="Recording duration in seconds; 0 means no time limit")
    parser.add_argument("--scan-timeout", type=float, default=10.0, help="BLE scan timeout in seconds")
    parser.add_argument("--format", choices=("window", "raw"), default="window", help="CSV layout")
    parser.add_argument(
        "--sensor-mode",
        choices=("dual", "single"),
        default="dual",
        help="Pair wrist/upper-arm packets, or accept legacy single-IMU packets",
    )
    parser.add_argument(
        "--delimiter",
        choices=("comma", "space", "semicolon"),
        default="comma",
        help="Column separator for output files",
    )
    parser.add_argument("--window-size", type=int, default=64, help="Samples per training row")
    parser.add_argument("--stride", type=int, help="Samples to advance after each row; default equals window size")
    parser.add_argument("--axes", choices=tuple(AXIS_FIELDS), default="all", help="Sensor axes to export")
    parser.add_argument(
        "--features",
        choices=("sensors", "relative", "both"),
        default="both",
        help="Dual mode features: physical sensors, wrist-minus-upper relative channels, or both",
    )
    parser.add_argument("--target-lines", type=int, help="Stop after this many CSV rows")
    parser.add_argument("--header", action="store_true", help="Write a header row in window mode")
    parser.add_argument("--label", default="", help="Optional label text for each window row")
    parser.add_argument("--label-column", action="store_true", help="Prepend label as the first column")
    args = parser.parse_args()

    if args.window_size <= 0:
        raise SystemExit("--window-size must be positive.")
    if args.stride is not None and args.stride <= 0:
        raise SystemExit("--stride must be positive.")

    asyncio.run(collect(args))


if __name__ == "__main__":
    main()

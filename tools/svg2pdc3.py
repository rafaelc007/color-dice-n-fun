#!/usr/bin/env python3
"""
Minimal SVG-to-PDC converter for Pebble Draw Command images.
Handles: path, polygon, line, polyline, rect, circle.
No dependency on pebble_image_routines.
"""

import xml.etree.ElementTree as ET
import argparse
import os
import struct
import sys
import re
import svg.path

DRAW_COMMAND_VERSION = 1
TYPE_PATH = 1
TYPE_CIRCLE = 2

XMLNS = '{http://www.w3.org/2000/svg}'


def rgb_hex_to_argb8(color_str, opacity=1.0):
    """Convert '#rrggbb' to Pebble ARGB8 byte. Returns 0 for None/'none'."""
    if not color_str or color_str == 'none' or color_str[0] != '#':
        return 0
    rgb = int(color_str[1:7], 16)
    r = (rgb >> 16) & 0xFF
    g = (rgb >> 8) & 0xFF
    b = rgb & 0xFF
    a = int(opacity * 255)
    # Truncate each channel to 2 bits (Pebble 64-color palette)
    a2 = (a >> 6) & 0x3
    r2 = (r >> 6) & 0x3
    g2 = (g >> 6) & 0x3
    b2 = (b >> 6) & 0x3
    return (a2 << 6) | (r2 << 4) | (g2 << 2) | b2


def pebble_coord(val):
    """Shift by -0.5 and round (Pebble coordinate transform)."""
    return round(val - 0.5)


def parse_points_str(s):
    """Parse SVG points attribute: '50,4 90,27 ...' -> [(50,4), (90,27), ...]"""
    pts = []
    for tok in s.strip().split():
        parts = tok.split(',')
        pts.append((float(parts[0]), float(parts[1])))
    return pts


def get_attr(elem, name, default=None):
    """Get attribute from element or its style string."""
    style = elem.get('style')
    if style:
        for item in style.split(';'):
            if ':' in item:
                k, v = item.split(':', 1)
                if k.strip() == name:
                    return v.strip()
    val = elem.get(name)
    return val if val is not None else default


def parse_element(elem, translate):
    """Parse an SVG element into (type, points, open, stroke_color, stroke_width, fill_color) or None."""
    tag = elem.tag.replace(XMLNS, '')

    stroke_str = get_attr(elem, 'stroke')
    fill_str = get_attr(elem, 'fill')
    sw_str = get_attr(elem, 'stroke-width', '1')
    s_opacity = float(get_attr(elem, 'stroke-opacity', '1'))
    f_opacity = float(get_attr(elem, 'fill-opacity', '1'))
    opacity = float(get_attr(elem, 'opacity', '1'))

    stroke_color = rgb_hex_to_argb8(stroke_str, s_opacity * opacity)
    fill_color = rgb_hex_to_argb8(fill_str, f_opacity * opacity)
    try:
        stroke_width = int(float(sw_str))
    except (ValueError, TypeError):
        stroke_width = 1

    if stroke_color == 0 and fill_color == 0:
        return None
    if stroke_color == 0:
        stroke_width = 0

    points = []
    path_open = False

    if tag == 'path':
        d = elem.get('d')
        if d:
            parsed = svg.path.parse_path(d)
            # Collect points, skipping Move segments (they just set position)
            points = []
            for seg in parsed:
                if isinstance(seg, svg.path.Move):
                    continue
                points.append((seg.start.real, seg.start.imag))
            if not points:
                return None
            # Check if path is closed
            last_end = parsed[-1].end
            first_start = points[0] if points else (0, 0)
            path_open = abs(last_end.real - first_start[0]) > 0.5 or abs(last_end.imag - first_start[1]) > 0.5
            if path_open:
                points.append((parsed[-1].end.real, parsed[-1].end.imag))
            # Remove duplicate last point if it matches first
            if len(points) > 1 and abs(points[0][0]-points[-1][0]) < 0.5 and abs(points[0][1]-points[-1][1]) < 0.5:
                points = points[:-1]
                path_open = False
        else:
            return None
    elif tag == 'polygon':
        points = parse_points_str(elem.get('points', ''))
        path_open = False
    elif tag == 'polyline':
        points = parse_points_str(elem.get('points', ''))
        path_open = True
    elif tag == 'line':
        points = [(float(elem.get('x1')), float(elem.get('y1'))),
                  (float(elem.get('x2')), float(elem.get('y2')))]
        path_open = True
    elif tag == 'rect':
        x = float(elem.get('x', '0'))
        y = float(elem.get('y', '0'))
        w = float(elem.get('width'))
        h = float(elem.get('height'))
        points = [(x, y), (x+w, y), (x+w, y+h), (x, y+h)]
        path_open = False
    elif tag == 'circle':
        cx = float(elem.get('cx', '0'))
        cy = float(elem.get('cy', '0'))
        r = float(elem.get('r', '0'))
        # Circle is a special command type
        center = (cx + translate[0], cy + translate[1])
        pc = (pebble_coord(center[0]), pebble_coord(center[1]))
        return ('circle', [pc], int(r), stroke_color, stroke_width, fill_color)
    else:
        return None

    if not points:
        return None

    # Apply translate and coordinate transform
    converted = []
    for px, py in points:
        converted.append((pebble_coord(px + translate[0]),
                          pebble_coord(py + translate[1])))

    return ('path', converted, path_open, stroke_color, stroke_width, fill_color)


def collect_elements(node, translate):
    """Recursively collect draw commands from SVG tree."""
    commands = []
    for child in node:
        tag = child.tag.replace(XMLNS, '')
        if tag in ('g', 'layer'):
            # Handle transform translate
            child_translate = list(translate)
            transform = child.get('transform', '')
            m = re.search(r'translate\(([-\d.]+)[,\s]+([-\d.]+)\)', transform)
            if m:
                child_translate[0] += float(m.group(1))
                child_translate[1] += float(m.group(2))
            commands.extend(collect_elements(child, child_translate))
        else:
            display = child.get('display')
            if display == 'none':
                continue
            cmd = parse_element(child, translate)
            if cmd:
                commands.append(cmd)
    return commands


def serialize_path(cmd):
    """Serialize a path command to bytes."""
    _, points, path_open, stroke_color, stroke_width, fill_color = cmd
    data = struct.pack('B', TYPE_PATH)          # type
    data += struct.pack('BBBB', 0, stroke_color, stroke_width, fill_color)
    data += struct.pack('BB', int(path_open), 0)  # open, unused
    data += struct.pack('H', len(points))
    for x, y in points:
        data += struct.pack('<hh', int(x), int(y))
    return data


def serialize_circle(cmd):
    """Serialize a circle command to bytes."""
    _, points, radius, stroke_color, stroke_width, fill_color = cmd
    data = struct.pack('B', TYPE_CIRCLE)
    data += struct.pack('BBBB', 0, stroke_color, stroke_width, fill_color)
    data += struct.pack('H', int(radius))
    data += struct.pack('H', 1)  # num_points = 1
    data += struct.pack('<hh', int(points[0][0]), int(points[0][1]))
    return data


def svg_to_pdc(svg_path, output_path=None, verbose=False):
    root = ET.parse(svg_path).getroot()

    # Get viewBox for translate and size
    vb = root.get('viewBox')
    if vb:
        parts = vb.split()
        origin = (float(parts[0]), float(parts[1]))
        size = (float(parts[2]), float(parts[3]))
    else:
        origin = (0, 0)
        w = float(root.get('width', '0'))
        h = float(root.get('height', '0'))
        size = (w, h)

    translate = (-origin[0], -origin[1])
    commands = collect_elements(root, translate)

    if verbose:
        print(f"SVG: {svg_path}")
        print(f"Canvas: {int(size[0])}x{int(size[1])}")
        print(f"Commands: {len(commands)}")
        for i, cmd in enumerate(commands):
            kind = cmd[0]
            if kind == 'path':
                _, pts, is_open, sc, sw, fc = cmd
                print(f"  [{i}] Path: {len(pts)} pts, open={is_open}, "
                      f"stroke=0x{sc:02X} w={sw}, fill=0x{fc:02X}")
            elif kind == 'circle':
                _, pts, r, sc, sw, fc = cmd
                print(f"  [{i}] Circle: center={pts[0]}, r={r}, "
                      f"stroke=0x{sc:02X} w={sw}, fill=0x{fc:02X}")

    # Serialize commands
    cmd_data = struct.pack('H', len(commands))
    for cmd in commands:
        if cmd[0] == 'path':
            cmd_data += serialize_path(cmd)
        elif cmd[0] == 'circle':
            cmd_data += serialize_circle(cmd)

    # Build image header
    header = struct.pack('<BBhh', DRAW_COMMAND_VERSION, 0,
                         int(round(size[0])), int(round(size[1])))
    image_data = header + cmd_data

    # Build file
    output = b'PDCI'
    output += struct.pack('I', len(image_data))
    output += image_data

    # Write output
    if output_path is None:
        base = os.path.splitext(svg_path)[0]
        output_path = base + '.pdc'
    with open(output_path, 'wb') as f:
        f.write(output)

    print(f"Wrote {output_path} ({len(output)} bytes, {len(commands)} commands)")
    return output_path


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Convert SVG to Pebble PDC image')
    parser.add_argument('svg', help='Input SVG file')
    parser.add_argument('-o', '--output', help='Output PDC file path')
    parser.add_argument('-v', '--verbose', action='store_true')
    args = parser.parse_args()
    svg_to_pdc(args.svg, args.output, args.verbose)

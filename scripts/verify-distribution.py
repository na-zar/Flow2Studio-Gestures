"""Inspect final source ZIP/app bytes against the reviewed inventory."""

import argparse

from distribution import collect_sources, stage_resources, verify_app, verify_archive

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("root")
parser.add_argument("--stage-resources")
parser.add_argument("--archive")
parser.add_argument("--app")
args = parser.parse_args()
if args.stage_resources:
    stage_resources(args.root, args.stage_resources)
if args.archive:
    verify_archive(args.root, args.archive)
if args.app:
    verify_app(args.root, args.app)
if not (args.stage_resources or args.archive or args.app):
    collect_sources(args.root)
print(
    "Passed: reviewed source-only distribution inventory"
    + (", final ZIP" if args.archive else "")
    + (", final app" if args.app else "")
)

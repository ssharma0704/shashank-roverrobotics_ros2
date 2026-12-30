#!/usr/bin/env bash
# Save the map that slam.launch.py is building:
#   ros2 run roverrobotics_navigation save_map.sh <name or path, without extension>
# Writes <name>.posegraph and <name>.data, which navigation.launch.py loads, and <name>.pgm and
# <name>.yaml, the picture of the map.
set -euo pipefail

if [ $# -ne 1 ] || [[ "$1" == -* ]]; then
    echo "Usage: ros2 run roverrobotics_navigation save_map.sh <name or path, without extension>" >&2
    exit 1
fi

# slam_toolbox writes relative to its own working directory, so give it a full path
map=$(realpath -m -- "$1")
if [[ "$map" =~ [^A-Za-z0-9_./-] ]]; then
    echo "Use only letters, digits, _, - and . in the map name and its folder: $map" >&2
    exit 1
fi
mkdir -p -- "$(dirname -- "$map")"

for file in "$map".{posegraph,data,pgm,yaml}; do
    if [ -e "$file" ]; then
        echo "$file already exists; choose another name" >&2
        exit 1
    fi
done

if ! grep -qx /slam_toolbox/serialize_map <<< "$(ros2 service list)"; then
    echo "SLAM is not running; start it with: ros2 launch roverrobotics_navigation slam.launch.py" >&2
    exit 1
fi

ros2 service call /slam_toolbox/serialize_map slam_toolbox/srv/SerializePoseGraph "{filename: '$map'}" > /dev/null
ros2 service call /slam_toolbox/save_map slam_toolbox/srv/SaveMap "{name: {data: '$map'}}" > /dev/null

# the calls return before a failure is visible here, so check the files themselves
for file in "$map".{posegraph,data,pgm,yaml}; do
    if [ ! -s "$file" ]; then
        echo "$file was not written; see the messages of slam.launch.py" >&2
        exit 1
    fi
done

echo "Saved $map"
echo "Navigate in it with:"
echo "  ros2 launch roverrobotics_navigation navigation.launch.py robot:=<robot> map_file_name:=$map"

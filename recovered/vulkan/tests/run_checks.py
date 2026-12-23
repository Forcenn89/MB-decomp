#!/usr/bin/env python3
"""Run the portable regression checks; no window or Vulkan driver is used."""

import argparse
import concurrent.futures
import contextlib
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="enable AddressSanitizer and UndefinedBehaviorSanitizer")
    parser.add_argument("--build-dir", type=Path, help="keep compiled checks here for debugging (default: disposable directory)")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[3]
    vulkan = root / "recovered/vulkan"
    compiler = shlex.split(os.environ.get("CXX", "g++"))
    flags = ["-std=c++17", "-O1", "-g", "-DMAGEBROS_ANALYSIS_TEST", "-DNOMINMAX"]
    if args.sanitize:
        flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    gameplay = re.search(r"add_library\(magebros_vulkan_gameplay STATIC\s+(.*?)\)",
                         (vulkan / "CMakeLists.txt").read_text(), re.S).group(1).split()
    menu = ["menu/menu_compat.cpp", "../src/XTitle.cpp", "../src/XGame.cpp", "../src/JSprite.cpp",
            "../src/JAscii.cpp", "../src/JStandard_Round.cpp", "../src/XStatus_Reset.cpp", "../src/JMidi.cpp"]
    groups = {
        "game": (gameplay, "gameplay/compat", []),
        "menu": (menu, "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
        "scene": (["level/level_data.cpp", "level/scene_data.cpp", "x_model.cpp"], "level", []),
        "scene_test": (["tests/test_scene_data.cpp"], "level", []),
        "editor_visibility_test": (["tests/test_editor_visibility.cpp"], "gameplay/compat", []),
        "custom_map_test": (["tests/test_custom_maps.cpp"], "level", []),
        "custom_editor_scene_test": (["tests/test_custom_editor_scene.cpp"], "gameplay/compat", []),
        "normal_test": (["tests/test_model_normals.cpp"], "level", []),
        "character_test": (["tests/test_player_characters.cpp"], "level", []),
        "wand_test": (["tests/test_player_wands.cpp"], "gameplay/compat", []),
        "wand_shooting_test": (["tests/test_wand_shooting.cpp"], "gameplay/compat", []),
        "map_test": (["tests/test_gameplay_maps.cpp"], "level", []),
        "combat_test": (["tests/test_combat.cpp"], "gameplay/compat", []),
        "boss_test": (["tests/test_bosses.cpp"], "gameplay/compat", []),
        "dragon_test": (["tests/test_dragon_chain.cpp"], "gameplay/compat", []),
        "enemy_test": (["tests/test_enemies.cpp"], "gameplay/compat", []),
        "object_test": (["tests/test_objects.cpp"], "gameplay/compat", []),
        "terrain_reference_test": (["tests/test_terrain_reference.cpp"], "level", []),
        "map_collision_test": (["tests/test_map_collisions.cpp"], "gameplay/compat", []),
        "particle_test": (["tests/test_particles.cpp"], "gameplay/compat", []),
        "menu_test": (["tests/test_menu.cpp"], "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
        "progress_test": (["tests/test_menu_progress.cpp"], "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
        "death_test": (["tests/test_death_draws.cpp"], "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
        "file_save_test": (["tests/test_file_saves.cpp"], "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
        "save_test": (["tests/test_save_store.cpp"], "menu/compat", ["-DMAGEBROS_VULKAN_MENU_ONLY"]),
    }
    context = contextlib.nullcontext(str(args.build_dir.resolve())) if args.build_dir else tempfile.TemporaryDirectory(prefix="magebros-checks-")
    with context as temporary:
        build = Path(temporary)
        build.mkdir(parents=True,exist_ok=True)
        objects = {}
        jobs = []
        for name, (sources, include, definitions) in groups.items():
            objects[name] = []
            for index, source in enumerate(sources):
                output = build / f"{name}_{index}.o"
                objects[name].append(output)
                jobs.append(compiler + flags + definitions + ["-I", str(vulkan / include), "-I", str(root / "recovered/include"),
                            "-c", str(vulkan / source), "-o", str(output)])

        def compile_one(command):
            result = subprocess.run(command, cwd=root, text=True, capture_output=True)
            if result.returncode:
                raise RuntimeError(shlex.join(command) + "\n" + result.stdout + result.stderr)

        with concurrent.futures.ThreadPoolExecutor(max_workers=3) as executor:
            list(executor.map(compile_one, jobs))
        print(f"Compiled {len(jobs)} source files", flush=True)
        checks = [
            ("terrain-reference", [objects["scene"][0]] + objects["terrain_reference_test"]),
            ("map-collisions", objects["game"] + objects["scene"] + objects["map_collision_test"]),
            ("objects", objects["game"] + objects["scene"] + objects["object_test"]),
            ("enemies", objects["game"] + objects["scene"] + objects["enemy_test"]),
            ("particles", objects["game"] + objects["scene"] + objects["particle_test"]),
            ("bosses", objects["game"] + objects["scene"] + objects["boss_test"]),
            ("dragon-chain", objects["game"] + objects["scene"] + objects["dragon_test"]),
            ("normals", [objects["scene"][2]] + objects["normal_test"]),
            ("scene", objects["scene"] + objects["scene_test"]),
            ("editor-visibility", objects["game"] + objects["scene"] + objects["editor_visibility_test"]),
            ("custom-maps", [objects["scene"][0]] + objects["custom_map_test"]),
            ("custom-editor-scene", objects["game"] + objects["scene"] + objects["custom_editor_scene_test"]),
            ("characters", objects["scene"] + objects["character_test"]),
            ("wands", objects["game"] + objects["scene"] + objects["wand_test"]),
            ("wand-shooting", objects["game"] + objects["scene"] + objects["wand_shooting_test"]),
            ("maps", objects["game"] + objects["scene"] + objects["map_test"]),
            ("combat", objects["game"] + [objects["scene"][0], objects["scene"][2]] + objects["combat_test"]),
            ("menu", objects["menu"] + objects["menu_test"]),
            ("progress", objects["game"] + objects["menu"] + objects["scene"][:1] + objects["progress_test"]),
            ("death", objects["game"] + objects["menu"] + objects["scene"] + objects["death_test"]),
        ]
        for name, inputs in checks:
            executable = build / name
            subprocess.run(compiler + flags + [str(p) for p in inputs] + ["-pthread", "-o", str(executable)], cwd=root, check=True)
            subprocess.run([str(executable)], cwd=root, check=True)
        persistent = build / "saves"
        executable = build / "save-process"
        subprocess.run(compiler + flags + [str(p) for p in objects["menu"]+objects["save_test"]] +
                       ["-pthread", "-o", str(executable)], cwd=root, check=True)
        for phase in ["write", "reload-delete", "verify-deleted"]:
            subprocess.run([str(executable), phase, str(persistent)], cwd=root, check=True)

        executable = build / "file-save-process"
        subprocess.run(compiler + flags + [str(p) for p in objects["menu"]+objects["file_save_test"]] +
                       ["-pthread", "-o", str(executable)], cwd=root, check=True)
        for phase in ["write", "reload-delete", "verify-deleted"]:
            subprocess.run([str(executable), phase, str(build/"local-save")], cwd=root, check=True)


if __name__ == "__main__":
    main()

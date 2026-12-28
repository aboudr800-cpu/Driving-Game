"""Builds Afterburner: python build.py [out.bin] [--draft] [--fine] [--only wing,splitter]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, '../kitlab')]
import kit, own, recipe
kit.run(recipe.KIT, HERE, vars(own))

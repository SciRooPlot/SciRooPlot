"""Shared building blocks of the SciRooPlot tests.

A test file defines its plots through the Python interface in one isolated project, runs the plot program once, reads the drawn
objects back from the ROOT file of mode root+ and checks them against an independent reference (plain ROOT, an invariant, the requested values).
It exits 0 if every check passes, 1 if one fails and 77 if it cannot run (shown as skipped by CTest).

Environment (set by CTest): SRP_PREFIX, a build or install directory with bin/plot; SRP_TESTS_WORK, the scratch folder of the test;
SRP_TESTS_FULL=1 for the full case lists (weekly), otherwise a subset holding every value of every dimension and many pairs of values.

framework: the work folder and the modules under test, checks, case lists, the files written by the output modes;
data: the inputs (data of every kind and variant, tables, colours, layouts, drawing options); references: what plain ROOT gives;
project: a project and its runs, the command line; definitions: the plot definition, the test values of its setters, random plot definitions.
A test imports what it uses from srptest itself.
"""

from .framework import *  # noqa: F403
from .data import *  # noqa: F403
from .project import *  # noqa: F403
from .references import *  # noqa: F403
from .definitions import *  # noqa: F403

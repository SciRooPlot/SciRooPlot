#import "@preview/polylux:0.4.0": *

// ---- palette -----------------------------------------------------------------------------------------------
#let ink = rgb("16233A")         // titles and dark surfaces
#let main-color = rgb("1C94A5")  // teal of the logo: links, prompts, highlights
#let accent-color = rgb("E0A526") // amber: one accent per slide (title bar, step numbers)
#let paper = rgb("FBFAF7")       // page background
#let muted = rgb("6B7686")       // secondary text
#let hairline = rgb("DCE1E7")
#let tint = rgb("EEF6F7")        // light teal surface

// ---- navigation: the part of the manual each slide belongs to ----------------------------------------------
#let parts = ("Setting Up", "Defining Plots", "Building Plots", "Processing Data", "Reference")
// a divider slide places a part marker; the header shows the last marker on or before its page
#let part-marker(title) = [#metadata(title)<part>]

#set page(
  width: 16in,
  height: 9in,
  margin: 0.5in,
  fill: paper,
  header-ascent: 34%,
  header: context {
    let n = counter(page).get().first()
    let total = counter(page).final().first()
    if n > 1 {
      set text(size: 11pt, fill: muted, top-edge: "cap-height")
      let part = query(<part>).filter(m => m.location().page() <= n)
      grid(
        columns: (1fr, 1.6in, auto),
        column-gutter: 12pt,
        align: horizon,
        [#text(weight: "bold", fill: main-color)[SciRooPlot] #h(0.4em) · #h(0.4em) #(if part.len() > 0 { part.last().value } else { "Introduction" })],
        box(width: 100%, height: 3pt, radius: 1.5pt, fill: hairline, place(box(width: 100% * n / total, height: 3pt, radius: 1.5pt, fill: main-color))),
        [#n / #total],
      )
    }
  },
)
#set text(
  // DejaVu Sans: on nearly every Linux system (and the CI runners) without an extra download
  font: "DejaVu Sans",
  size: 16pt,
  fill: rgb("1F2933"),
  // lines as tall as before with Arial: the cap height of DejaVu Sans (0.73em) would make every line taller
  top-edge: 0.688em,
)
#set list(marker: text(fill: main-color)[•])
#show strong: set text(fill: ink)
// code keeps the line height of its own font
#show raw: set text(top-edge: "cap-height")

#let lang = sys.inputs.lang
#let version = sys.inputs.at("version", default: none)  // the docs CI passes the version of CMakeLists.txt

#let plot-def-file = {
  if lang == "py" {
    [`DefinePlots.py`]
  } else {
    [`DefinePlots.cpp`]
  }
}

#let feature(title, desc) = rect(
  radius: 8pt,
  fill: white,
  stroke: 1pt + hairline,
  inset: 10pt,
)[
  *#title*

  #v(0.3em)

  #desc
]

#let slide-title(title) = {
  text(
    fill: ink,
    size: 26pt,
    weight: "bold",
  )[ = #title ]
  // zero height like the stroke of a line, so the content area of the slides is unchanged
  box(width: 100%, height: 0pt, {
    place(horizon, line(length: 100%, stroke: 1pt + hairline))
    place(horizon, line(length: 2.2in, stroke: (paint: accent-color, thickness: 4pt, cap: "round")))
  })
  v(0.5em)
}

// one-sentence take-home message of a slide
#let key-idea(body, label: "Key idea") = block(
  fill: tint,
  stroke: (left: 4pt + main-color),
  radius: (right: 8pt),
  inset: (x: 14pt, y: 10pt),
  width: 100%,
)[#text(weight: "bold", fill: main-color)[#label] #h(0.6em) #body]

// the parts of the manual as a row of chips, the current one highlighted
#let roadmap(current) = grid(
  columns: parts.len(),
  column-gutter: 10pt,
  ..parts.enumerate().map(((i, p)) => {
    let on = i + 1 == current
    box(
      width: 100%,
      fill: if on { ink } else { white },
      stroke: 1pt + if on { ink } else { hairline },
      radius: 8pt,
      inset: (x: 12pt, y: 10pt),
    )[
      #text(size: 15pt, weight: "bold", fill: if on { accent-color } else { muted })[#(i + 1)]
      #h(0.4em)
      #text(size: 15pt, weight: "bold", fill: if on { white } else { muted })[#p]
    ]
  })
)

// divider slide opening part n of the manual: what it is about and what the reader will be able to do afterwards
#let section-slide(title, n, blurb, goals) = slide[
  #part-marker(title)
  #v(1fr)
  #grid(
    columns: (3.4in, 1fr),
    align: (left + horizon, left + horizon),
    text(size: 150pt, weight: "bold", fill: accent-color)[#n],
    [
      #text(size: 44pt, weight: "bold", fill: ink)[#title]
      #v(0.2em)
      #text(size: 22pt, fill: muted)[#blurb]
    ],
  )
  #v(0.8em)
  #block(inset: (left: 3.4in))[
    #text(size: 16pt, weight: "bold", fill: main-color)[AFTER THIS PART YOU CAN]
    #v(0.2em)
    #set text(size: 19pt)
    #for g in goals [ #text(fill: accent-color)[✓] #h(0.3em) #g \ ]
  ]
  #v(1fr)
  #roadmap(n)
]

#let code-block(cpp, py) = {
  block(
    fill: white,
    stroke: 1pt + hairline,
    radius: 10pt,
    inset: 14pt,
    width: 98%,
  )[
    #place(top + right, dx: 6pt, dy: -6pt, box(fill: tint, radius: 4pt, inset: (x: 6pt, y: 3pt),
      text(size: 10pt, weight: "bold", fill: main-color, top-edge: "cap-height")[#(if lang == "py" { "Python" } else { "C++" })]))
    #(if lang == "py" { py } else { cpp })
  ]
}
#let prompt = text(fill: main-color, weight: "bold")[\$]
#let terminal(body, size: 16pt, inset: 15pt, width: auto) = block(
  width: width,
  fill: rgb("F3F5F8"),
  stroke: 1pt + hairline,
  radius: 10pt,
  inset: inset,
)[
  #set text(font: "DejaVu Sans Mono", size: size)
  // straight quotes, so that commands can be copied from the slides
  #set smartquote(enabled: false)
  #body
]

#let card(title, color, body, width: auto, inset: 15pt, title-size: 24pt) = rect(
  fill: white,
  stroke: 1pt + hairline,
  radius: 10pt,
  inset: inset,
  width: width,
)[
  #text(
    size: title-size,
    weight: "bold",
    fill: color,
  )[#title]
  #linebreak()
  #body
]

#let names(..items) = items.pos().map(i => raw(i)).join(linebreak())

#let step(n, title, desc) = rect(
  fill: white,
  stroke: (top: 5pt + accent-color, rest: 1pt + hairline),
  radius: 10pt,
  inset: 20pt,
  width: 100%,
)[
  // no step number: the arrows give the order, and numbers are reserved for the parts of the manual
  #align(center)[
    #text(size: 24pt, weight: "bold", fill: ink)[#title]
    #v(0.4em)
    #text(size: 14.5pt)[#desc]
  ]
]

#let flow-arrow = align(center + horizon)[
  #text(size: 40pt, fill: accent-color, weight: "bold")[→]
]

#let api-table(rows, col-widths: (44%, 56%), text-size: 11.5pt) = block(
  fill: white,
  stroke: 1pt + hairline,
  radius: 10pt,
  inset: 0pt,
  width: 100%,
  clip: true,
)[
  #set text(size: text-size)
  #table(
    columns: col-widths,
    stroke: none,
    inset: (x: 0.6em, y: 0.5em),
    align: (left + top, left + top),
    fill: (x, y) => if calc.rem(y, 2) == 0 { tint } else { white },
    ..rows
  )
]

#let api-section(title, rows, col-widths: (44%, 56%), text-size: 11.5pt) = [
  #box(width: 9pt, height: 9pt, fill: accent-color, radius: 2pt) #h(0.3em) #text(size: 18pt, weight: "bold", fill: ink)[#title]
  #v(0.3em)
  #api-table(rows, col-widths: col-widths, text-size: text-size)
]

#show raw.where(block: false): it => {
  if lang == "py" {
    let t = it.text
    t = t.replace("{}", "None")
    t = t.replace("::", ".")
    t = t.replace(regex("\btrue\b"), "True")
    t = t.replace(regex("\bfalse\b"), "False")
    // raw's own 0.8em size is already in effect inside this show rule, so only
    // the font is set here (an extra size: 0.8em would shrink the code to 0.64em).
    text(font: "DejaVu Sans Mono", t)
  } else {
    it
  }
}


// background = the dark of the logo, so the logo sits seamlessly on the page
#page(fill: rgb("141A24"), margin: 0.8in)[
  #grid(
    columns: (1fr, 6.2in),
    column-gutter: 0.4in,
    align: (left + horizon, center + horizon),
    [
      #stack(spacing: 24pt, ..("SciRooPlot", "User Manual").map(t => text(size: 66pt, weight: "bold", fill: white, t)))
      #v(0.4em)
      #box(width: 2.2in, height: 5pt, fill: accent-color, radius: 2.5pt)
      #v(0.6em)
      #text(size: 26pt, fill: rgb("B8C2D0"))[ROOT-based C++ and Python framework \ to define, organize and generate plots.]
      #v(1.6em)
      #box(fill: main-color, radius: 6pt, inset: (x: 14pt, y: 9pt),
        text(size: 18pt, weight: "bold", fill: white)[#if lang == "py" { "Python Version" } else { "C++ Version" }])
      #if version != none [
        #v(0.8em)
        #text(size: 18pt, fill: rgb("B8C2D0"))[SciRooPlot #version]
      ]
    ],
    image("logo.png", width: 6in),
  )
]


#slide[
  #slide-title("Why SciRooPlot?")

  #grid(
    columns: (65%, 5%, 30%),
    [
      #v(1em)
      *What gets in the way when plotting with ROOT*
      - A good-looking figure takes a long macro: open files, arrange pads, match text sizes, find a place for the legend.

      - The code is copied from macro to macro, and the figures slowly stop looking alike.
      - Plots made inside the analysis code need the whole analysis to run again for a new colour.
      - Months later, nobody knows which macro made which figure.

      #v(2em)
      *What SciRooPlot does about it*
      - You write down what a figure shows: which data, in which style, with which axis titles.

      - It finds the data by name, in any number of files, folders and lists.
      - All your figures share one look, from a single plot to a grid of panels.
      - Every plot has a name: one command shows it or writes it as a pdf.
      - ROOT still does the drawing, so its colours, markers, text syntax and draw options all work.
      #if lang == "py" [
        - Your data can also be numpy arrays or pandas tables; no ROOT knowledge is needed for that.
      ]
    ],
    [],
    [
      #align(center)[
        #v(2em)
        #card("ROOT", black, title-size: 20pt)[
          stores and draws \ histograms, graphs, \ functions and trees
        ]
        #v(0.1em)
        #text(size: 28pt, fill: main-color)[+]
        #v(0.1em)
        #card("SciRooPlot", main-color, title-size: 20pt)[
          ✓ short plot definitions \ ✓ data found by name \ ✓ one look for all figures \ ✓ all plots in one project
        ]
      ]
    ],
  )
]


// the same plot written as a plain ROOT macro (root-examples/), shown next to its SciRooPlot definition
#let root-macro-lines = {
  let lines = read("root-examples/ptSpectrumRatio.C").trim().split("\n")
  // skip the comment block at the top of the file
  while lines.len() > 0 and lines.first().starts-with("//") { lines = lines.slice(1) }
  lines
}
// lines of code: neither empty nor comments nor the frame of the macro function (its signature and outer braces),
// which the SciRooPlot side has no counterpart for in the comparison
#let counted(lines) = lines.filter(l => {
  let t = l.trim()
  t != "" and not t.starts-with("//") and not l.starts-with("void ") and l != "{" and l != "}"
}).len()

#slide[
  #slide-title("An Everyday Example: Spectra and their Ratio")
  #let srp-cpp = ```cpp
  PlotManager pm("myProject");
  pm.AddDataSource("data", "~/data/spectra.root:data");
  pm.AddDataSource("mc", "~/data/spectra.root:mc");
  pm.AddBasePlot(PlotManager::MakeBasePlot("1d_ratio"));

  Plot plot("ptSpectrumRatio", "spectra", "1d_ratio");
  plot[1].AddData("ptSpec", "data", "data")
         .SetMarker(kFullCircle, 1.0, kBlack);
  plot[1].AddData("ptSpec", "mc", "simulation")
         .SetDrawOption(hist_open).SetLine(kSolid, 3.0, "#d6403a");
  plot[1].AddLegend();
  plot[1].AddText({"Example Experiment",
                   "pp, #sqrt{#it{s}} = 13.6 TeV", "|#eta| < 0.8"});
  plot[1]['Y'].SetLog();
  plot[2].AddRatio({"ptSpec", "data"}, {"ptSpec", "mc"}).SetRangeX(0.15, 6.0);
  plot[2].SetRefFunc("1").SetLine(kSolid, 2.0, "#d6403a");
  plot[2]['Y'].SetTitle("data / sim.").SetRange(0.8, 1.6);
  plot[0]['X'].SetLog().SetRange(0.15, 10.0);
  pm.AddPlot(plot);
  pm.SaveProject();
  ```
  #let srp-py = ```python
  pm = PlotManager("myProject")
  pm.AddDataSource("data", "~/data/spectra.root:data")
  pm.AddDataSource("mc", "~/data/spectra.root:mc")
  pm.AddBasePlot(PlotManager.MakeBasePlot("1d_ratio"))

  plot = Plot("ptSpectrumRatio", "spectra", "1d_ratio")
  plot[1].AddData("ptSpec", "data", "data") \
         .SetMarker(kFullCircle, 1.0, kBlack)
  plot[1].AddData("ptSpec", "mc", "simulation") \
         .SetDrawOption(hist_open).SetLine(kSolid, 3.0, "#d6403a")
  plot[1].AddLegend()
  plot[1].AddText(["Example Experiment",
                   "pp, #sqrt{#it{s}} = 13.6 TeV", "|#eta| < 0.8"])
  plot[1]['Y'].SetLog()
  plot[2].AddRatio(["ptSpec", "data"], ["ptSpec", "mc"]).SetRangeX(0.15, 6.0)
  plot[2].SetRefFunc("1").SetLine(kSolid, 2.0, "#d6403a")
  plot[2]['Y'].SetTitle("data / sim.").SetRange(0.8, 1.6)
  plot[0]['X'].SetLog().SetRange(0.15, 10.0)
  pm.AddPlot(plot)
  pm.SaveProject()
  ```
  #let srp-code = if lang == "py" { srp-py } else { srp-cpp }
  #let lines = root-macro-lines
  // split the macro into two columns at the empty line closest to its middle
  #let cut = {
    let empty = range(lines.len()).filter(i => lines.at(i).trim() == "")
    empty.sorted(key: i => calc.abs(i - lines.len() / 2)).first()
  }
  #let macro-col(part) = raw(part.join("\n"), lang: "cpp", block: true)
  #grid(
    columns: (8.7in, 1fr),
    column-gutter: 0.3in,
    [
      #card(
        [Plain ROOT #h(1fr) #text(size: 14pt, weight: "regular", fill: muted)[#counted(lines) lines]],
        ink,
        width: 100%,
        title-size: 20pt,
      )[
        #set text(size: 6.8pt)
        #grid(columns: (1fr, 1fr), column-gutter: 14pt, macro-col(lines.slice(0, cut)), macro-col(lines.slice(cut + 1)))
      ]
    ],
    [
      #card(
        [SciRooPlot #h(1fr) #text(size: 14pt, weight: "regular", fill: muted)[#counted(srp-code.text.split("\n")) lines]],
        main-color,
        width: 100%,
        title-size: 20pt,
      )[
        #set text(size: 9.5pt)
        #srp-code
        #v(-0.3em)
        #text(size: 13pt)[#prompt `plot spectra ptSpectrumRatio pdf`]
      ]
      #v(-0.2em)
      #grid(
        columns: (1fr, 1fr),
        column-gutter: 10pt,
        align: center,
        image("root-examples/ptSpectrumRatio_root.png", height: 1.5in),
        image("root-examples/ptSpectrumRatio_scirooplot.png", height: 1.5in),
        text(size: 12pt, fill: muted)[plain ROOT], text(size: 12pt, fill: muted)[SciRooPlot],
      )
      #v(-0.2em)
      #key-idea[#set text(size: 13pt); Same plot, without file handling, pads, margins, text sizes and box placement.]
    ],
  )
]

#slide[
  #slide-title("SciRooPlot Workflow")
  #v(1fr)
  #grid(
    columns: (1fr, 3.2em, 1fr, 3.2em, 1fr, 3.2em, 1fr),
    align: (top, horizon, top, horizon, top, horizon, top),
    step("1", "Store", "Keep your analysis results in ROOT or CSV files."),
    flow-arrow,
    step("2", "Define", [Describe the plots you want, in C++ or Python.]),
    flow-arrow,
    step("3", "Generate", [Browse and export plots with the `plot` command.]),
    flow-arrow,
    step("4", "Organize", [Manage projects and settings with `srp`.]),
  )
  #v(1fr)
  #key-idea[You describe _what_ a figure shows, once. SciRooPlot finds the data, draws it with ROOT, and keeps every plot of your project in one place.]
  #v(1fr)
  // who should read what: this manual is long, and nobody needs all of it
  #let reader(who, what) = rect(width: 100%, height: 1.75in, fill: white, stroke: 1pt + hairline, radius: 10pt, inset: 14pt)[
    #text(size: 17pt, weight: "bold", fill: main-color)[#who]
    #v(0.1em)
    #set text(size: 14.5pt)
    #what
  ]
  #let site(anchor, body) = link("https://scirooplot.github.io/SciRooPlot/#" + anchor)[#text(fill: main-color)[#body]]
  #text(size: 18pt, weight: "bold", fill: ink)[Where to start]
  #v(-0.2em)
  #grid(
    columns: (1fr, 1fr, 1fr),
    column-gutter: 0.3in,
    reader("You are new to ROOT", [Parts 1 to 3, in order and typing along. The #site("tour")[guided tour] of the website goes the same way in small steps and explains every ROOT term.]),
    reader("You know ROOT", [Part 1, then what you need of parts 2 to 4. The website shows nine figures #site("from-root")[as ROOT macro and in SciRooPlot], line by line.]),
    reader("You use numpy or pandas", [#if lang == "py" [Part 1, then #link(<numpy-helpers>)[#text(fill: main-color)[Data from numpy and pandas]] and part 3.] else [The Python version of this manual.] The website compares the calls #site("numpy")[with those of matplotlib].]),
  )
]


#section-slide("Setting Up", 1, [Install SciRooPlot and get a first plot on screen.], (
  [install it with conda, homebrew or from source,],
  [create a project and run your first plot,],
  [show and save plots, and switch between projects.],
))

#slide[
  #slide-title("Installation")
  // one way of installing per row: name and when to pick it on the left, the commands on the right
  #let route(n, name, desc, commands) = rect(width: 100%, fill: white, stroke: 1pt + hairline, radius: 10pt, inset: 16pt)[
    #grid(
      columns: (3.9in, 1fr),
      column-gutter: 0.3in,
      align: (left + horizon, left + horizon),
      [
        #box(fill: accent-color, radius: 100%, width: 1.6em, height: 1.6em, align(center + horizon, text(size: 15pt, weight: "bold", fill: white)[#n]))
        #h(0.3em)
        #text(size: 22pt, weight: "bold", fill: ink)[#name]
        #v(-0.4em)
        #text(size: 15pt, fill: muted)[#desc]
      ],
      terminal(size: 13pt, inset: 12pt, width: 100%, commands),
    )
  ]
  #text(size: 20pt)[Pick *one* of three ways -- each gives you the `srp` and `plot` commands. Linux and macOS.]
  #v(1fr)
  #stack(spacing: 14pt,
  route("A", "Homebrew", [The prebuilt package \ from the SciRooPlot tap.])[
    #prompt brew tap SciRooPlot/scirooplot \
    #prompt brew install scirooplot \
    #prompt source "\$(brew -\-prefix scirooplot)/share/scirooplot/env.sh"
  ],
  route("B", "Conda", [The conda-forge package, \ into the active environment.])[
    #prompt conda install conda-forge::scirooplot \
    #prompt source "\$\{CONDA_PREFIX\}/share/scirooplot/env.sh"
  ],
  route("C", "From source", [Needs #link("https://github.com/root-project/root")[#text(fill: main-color)[ROOT]] (6.36.04 or newer) \ and #link("https://www.boost.org/")[#text(fill: main-color)[Boost]] installed already.])[
    #prompt git clone https://github.com/SciRooPlot/SciRooPlot.git \
    #prompt cd SciRooPlot && ./scripts/install.sh \
    #prompt source ./install/share/scirooplot/env.sh
  ],
  )
  #v(1fr)
  #grid(
    columns: (1fr, 1fr),
    column-gutter: 0.3in,
    key-idea(label: "In every shell")[#set text(size: 15pt); The last line of each way, `source …/env.sh`, adds `srp` and `plot` to the shell. Put it into `~/.bashrc` or `~/.zshrc` (from source: the absolute path the installer prints) to have them in every new shell.],
    key-idea(label: "Updates")[#set text(size: 15pt); Later on, `srp update` upgrades SciRooPlot in place, whichever way you installed it.],
  )
]


#slide[
  #slide-title("Your First Project")
  #let folder-struct = {
    if lang == "py" {
      terminal(size: 16pt, inset: 10pt)[
        ```text
        myProject/
        ├── DefinePlots.py    your plot definitions
        └── output/           exported plots
        ```
      ]
    } else {
      terminal(size: 16pt, inset: 10pt)[
        ```text
        myProject/
        ├── CMakeLists.txt
        ├── DefinePlots.cpp   your plot definitions
        ├── build/            compiled program
        └── output/           exported plots
        ```
      ]
    }
  }
  #grid(
    columns: (52%, 45%),
    gutter: 3%,
    [
      - Create a project with a minimal working setup:
        #if lang == "py" {
          terminal[
            #prompt srp init-py \<project\> [\<dir\>]
          ]
        } else {
          terminal[
            #prompt srp init-cpp \<project\> [\<dir\>]
          ]
        }

      - Creates `./<project>` (or `./<dir>`), #if lang == "py" [runs the script] else [builds and runs the program], and registers and selects the project:

        #folder-struct

      - It already contains one plot, so your first plot is just:
        #terminal[
          #prompt plot myGroup myFirstPlot
        ]

      - Define your own plots in #plot-def-file -- `plot` #if lang == "py" [re-runs it] else [rebuilds and re-runs it] automatically whenever it changed.
    ],
    [
      #card(
        "Learn from the examples",
        main-color,
        width: 100%,
        title-size: 20pt,
        [
          #set text(size: 16pt)
          A project with many commented example plots and the example data they use -- Higgs searches, spectra, detector performance, jets and heavy ions:
          #v(-0.3em)
          #terminal(size: 14pt, inset: 10pt)[
            #if lang == "py" [#prompt srp example-py \<project\> [\<dir\>]] else [#prompt srp example-cpp \<project\> [\<dir\>]]
          ]
          #v(-0.3em)
          Browse its Higgs plots, or export them all as pdf (`.+` stands for any name):
          #v(-0.3em)
          #terminal(size: 14pt, inset: 10pt)[
            #prompt plot higgs .+

            #prompt plot higgs .+ pdf
          ]
          #v(-0.3em)
          To see how something is done, look it up in its #plot-def-file and copy what you need.
        ],
      )
    ],
  )
]

#slide[
  #slide-title("Making Plots: the plot Command")
  #grid(
    columns: (55%, 40%),
    gutter: 5%,
    [
      - Plots specified in #plot-def-file have a unique *name* within a *group*, which can have subgroups (e.g. `higgs/diphoton`).

      - These identifiers select plots on the command line:
        #terminal[
          #prompt plot \<group\> \<name\> [\<mode\>]
        ]

      - The Tab key completes groups and names. Both can be patterns that match several plots (see right). Without a mode, the plots open in a window.

      #block(
        fill: rgb("fafafa"),
        stroke: 1pt + rgb("d0d7de"),
        radius: 10pt,
        inset: 10pt,
      )[
        #table(
          columns: (20%, 80%),
          stroke: none,
          align: (left + horizon, left + horizon),
          table.header([*Mode*], [*Description*]),
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`show`, `spread`], [Show plots one by one (default) or all at once.],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`list, print`],
          [List plots matching the request or print their settings.],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`pdf`, `eps`, `ps`,#linebreak()`svg`, `png`, `jpg`, `gif`],
          [Export each plot into `<outdir>/<group>/` (also `root`, `json`, `xml`, `html`; several at once: `pdf,png`; `pdf+`: one pdf, a page per plot).],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`macro`], [Generate ROOT `.C` macros that reproduce the plots.],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`gif+`],
          [Combine matching plots into an animated GIF #linebreak() (`gif+N`: frame delay in units of 10 ms; `gif+N++` loops).],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`root+`], [Save all requested plots into a single ROOT file.],
          table.hline(stroke: 1pt + rgb("d0d7de")),
          [`data`], [Save input data for requested plots into a ROOT file.],
        )
      ]
    ],
    [
      #card(
        "Several plots at once",
        main-color,
        width: 100%,
        title-size: 20pt,
        [
          #set text(size: 16pt)

          *`moneyPlot1` and `2`, or all that start like it*
          #v(-0.5em)
          #terminal(size: 14pt, inset: 10pt)[
            #prompt plot paperPlots moneyPlot[12]

            #prompt plot paperPlots moneyPlot.\*
          ]

          *All plots of a group and its subgroups*
          #v(-0.5em)
          #terminal(size: 14pt, inset: 10pt)[
            #prompt plot paperPlots .+
          ]

          *Only a subgroup, or no subgroups*
          #v(-0.5em)
          #terminal(size: 14pt, inset: 10pt)[
            #prompt plot paperPlots/QA .+

            #prompt plot paperPlots\$ .+
          ]

          *One name or another*
          #v(-0.5em)
          #terminal(size: 14pt, inset: 10pt)[
            #prompt plot paperPlots \'pt(Spec|Mean)\'
          ]
          These are regular expressions for the whole name: `.` is any character, `+` one or more, `*` any number. Put quotes around a pattern with `()` or `|`.
        ],
      )
    ],
  )
]

#slide[
  #slide-title("Managing Projects")
  #let cmd-table(..rows) = {
    set text(size: 13pt)
    table(
      columns: (auto, 1fr),
      stroke: none,
      inset: (x: 0pt, y: 0.3em),
      column-gutter: 1em,
      align: left + top,
      ..rows
    )
  }
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #card(
        "Projects",
        main-color,
        width: 100%,
        title-size: 20pt,
        cmd-table(
          [#prompt `srp projects [<project>]`], [All projects (the current one marked) or one: program, output folder, settings, plots, inputs, last saved.],
          [#prompt `srp select <project>`], [Select the project that `plot` works on.],
          [#prompt `srp add <project> <program> [<outdir>]`], [Register an existing program as project (rebuilt automatically if it lives in a CMake build directory).],
          [#prompt `srp rename <project> <name>`], [Rename a project (then also adjust the name given to `PlotManager`).],
          [#prompt `srp remove <project>`], [Unregister the project and delete its stored plot definitions (user code and output are kept).],
          [#prompt `srp clean`], [Remove all projects whose program folder no longer exists.],
          [#prompt `srp cd|edit|out [<project>]`], [Go to the folder of the project's program, open its source files, or open its output folder.],
        ),
      )
      #v(-0.4em)
      #text(size: 14pt)[Instead of a project name, `@current` refers to the selected project.]
    ],
    [
      #card(
        "Project properties",
        main-color,
        width: 100%,
        title-size: 20pt,
        cmd-table(
          [#prompt `srp set <project> outdir <path>`], [Where exported plots are stored (one subfolder per group).],
          [#prompt `srp set <project> program <path>`], [The program `plot` runs to update the plot definitions.],
          [#prompt `srp set <project> <name> <value>`], [A setting the program declares and reads with `pm.Setting("<name>", <default>)`.],
          [#prompt `srp get|unset <project> <name>`], [Read a property, or go back to the default.],
        ),
      )
      #v(-0.4em)
      #card(
        "Settings & tools",
        main-color,
        width: 100%,
        title-size: 20pt,
        cmd-table(
          [#prompt `srp plotmode <mode>`], [Default mode of `plot` (initially `show`).],
          [#prompt `srp matchmode exact|contains`], [Match whole names or any part.],
          [#prompt `srp matchcase sensitive|insensitive`], [Case sensitivity of the patterns.],
          [#prompt `srp screenscale|bitmapscale <factor>`], [Size of plots on screen, or resolution of png/jpg/gif files (initially `1`).],
          [#prompt `srp print|open <file>`], [List a ROOT file, table or data source, or open it in a `TBrowser`.],
          [#prompt `srp plot|compare <file> ...`], [Show objects of a file, or compare the histograms of two, without a program.],
          [#prompt `srp colorwheel [<file>]`], [ROOT's colours and their names (or saved to a file).],
          [#prompt `srp settings|info|help`], [Settings, installation, all commands.],
        ),
      )
    ],
  )
]

#section-slide("Defining Plots", 2, [Tell SciRooPlot where your data lives and which plots to make.], (
  [read the structure of a plot definition file,],
  [split many plots across several files,],
  [point plots to data in ROOT and CSV files.],
))

#slide[
  #slide-title("The Structure of a Program")
  #grid(
    columns: (40%, 57%),
    gutter: 3%,
    [
      The words used in this manual:
      - *Project*: your program and its plots, handled by the `PlotManager`.

      - *Data source*: a short name you give to your input files. Data is found in it by its own name.

      - *Plot*: one figure. It has a name and belongs to a *group*, like a file to a folder.

      - *Base plot*: the layout a plot is drawn on, with its panels, margins and text sizes.

      - *Pad*: one panel, `plot[1]`, `plot[2]`, ... It holds the axes, data, legends and texts. `plot[0]` stands for all pads.

      #terminal(size: 14pt, inset: 10pt)[
        ```
        PlotManager
        ├── Plot
        │     ├── Pad: Axis, Data, Legend, Text
        │     ├── Pad
        │     └── ...
        └── Plot ...
        ```]
    ],
    [
      #text(fill: gray)[*#plot-def-file*]
      #v(-0.8em)
      #code-block(
        [
          ```cpp
          #include "SciRooPlot/PlotManager.h"
          using namespace SciRooPlot;

          int main() {
            PlotManager pm("myProject");
            pm.AddDataSource("dataSource", "/path/to/file.root");
            pm.AddBasePlot(PlotManager::MakeBasePlot("1d"));
            { // ---------------------------------------------------------
              Plot plot("plotName", "groupName", "1d");
              plot[1].AddData("dataObjectName", "dataSource", "my label");
              plot[1].AddLegend();
              plot[1].AddText("some text");
              plot[1]['X'].SetTitle("x axis title");
              pm.AddPlot(plot);
            } // ---------------------------------------------------------
            pm.SaveProject();
          }
          ```
        ],
        [
          ```python
          from SciRooPlot import *

          def main():
            pm = PlotManager("myProject")
            pm.AddDataSource("dataSource", "/path/to/file.root")
            pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
            # -----------------------------------------------------------
            plot = Plot("plotName", "groupName", "1d")
            plot[1].AddData("dataObjectName", "dataSource", "my label")
            plot[1].AddLegend()
            plot[1].AddText("some text")
            plot[1]['X'].SetTitle("x axis title")
            pm.AddPlot(plot)
            # -----------------------------------------------------------
            pm.SaveProject()

          if __name__ == "__main__":
            main()
          ```
        ],
      )
      #v(1em)
      #let link-to-other-doc = {
        [
          This documentation uses the
          #if lang == "py" {
            [Python interface. #linebreak() Find the #link("https://scirooplot.github.io/SciRooPlot/slides/SciRooPlot_UserManual_cpp.pdf")[#text(fill: main-color)[C++ version]] here.]
          } else {
            [C++ interface. #linebreak() Find the #link("https://scirooplot.github.io/SciRooPlot/slides/SciRooPlot_UserManual_py.pdf")[#text(fill: main-color)[Python version]] here.]
          }
        ]
      }
      #card(
        "Language Note",
        main-color,
        [
          #link-to-other-doc
        ],
      )

    ],
  )
]



#slide[
  #slide-title("From Code to Figure")
  #grid(
    columns: (59%, 39%),
    gutter: 2%,
    [
      #set text(size: 14.5pt)
      #code-block(
        [
          ```cpp
          // two inputs: the folders "data" and "mc" of the same file
          const std::string file = "${SCIROOPLOT_DATA_DIR}/ExampleData/spectra.root";
          pm.AddDataSource("data", file + ":data");
          pm.AddDataSource("mc", file + ":mc");

          // name, group and base plot
          Plot plot("ptSpectrum", "spectra", "1d");

          // name in the file, data source, label in the legend; then the look
          plot[1].AddData("ptSpec", "data", "data")
                 .SetMarker(kFullCircle, 1.0, kBlack);
          plot[1].AddData("ptSpec", "mc", "simulation")
                 .SetDrawOption(hist_open).SetLine(kSolid, 3.0, kRed + 1);

          // ROOT writes italic as #it{} and a subscript as _{}
          plot[1]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})").SetLog();
          plot[1]['Y'].SetLog();

          // both find a free place by themselves
          plot[1].AddLegend();
          plot[1].AddText({"My Experiment", "pp, #sqrt{#it{s}} = 13.6 TeV"});
          pm.AddPlot(plot);
          ```
        ],
        [
          ```python
          # two inputs: the folders "data" and "mc" of the same file
          file = "${SCIROOPLOT_DATA_DIR}/ExampleData/spectra.root"
          pm.AddDataSource("data", file + ":data")
          pm.AddDataSource("mc", file + ":mc")

          # name, group and base plot
          plot = Plot("ptSpectrum", "spectra", "1d")

          # name in the file, data source, label in the legend; then the look
          plot[1].AddData("ptSpec", "data", "data") \
                 .SetMarker(kFullCircle, 1.0, kBlack)
          plot[1].AddData("ptSpec", "mc", "simulation") \
                 .SetDrawOption(hist_open).SetLine(kSolid, 3.0, kRed + 1)

          # ROOT writes italic as #it{} and a subscript as _{}
          plot[1]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})").SetLog()
          plot[1]['Y'].SetLog()

          # both find a free place by themselves
          plot[1].AddLegend()
          plot[1].AddText(["My Experiment", "pp, #sqrt{#it{s}} = 13.6 TeV"])
          pm.AddPlot(plot)
          ```
        ],
      )
      #v(-0.3em)
      #set text(size: 16pt)
      The file comes with SciRooPlot: put the lines into the project of #if lang == "py" [`srp init-py`] else [`srp init-cpp`] and try them.
    ],
    [
      #terminal(size: 15pt, inset: 12pt, width: 100%)[#prompt plot spectra ptSpectrum]
      #image("plots/ptSpectrum.png", width: 100%)
    ],
  )
]

#slide[
  #slide-title("Splitting Plots Across Multiple Files")
  #grid(
    columns: (42%, 55%),
    gutter: 3%,
    [
      - As #plot-def-file grows, split it into several files -- e.g. one per figure group -- each holding a plain function that takes the `PlotManager`.

      #if lang == "cpp" [
        - Each file includes `SciRooPlot/PlotManager.h`; declare its function in #plot-def-file (or a shared header) and call it from `main()`.

        - Every file is a separate translation unit -- add it to `CMakeLists.txt`'s `SOURCES` list, or the build won't see it.
      ] else [
        - Each module starts with `from SciRooPlot import *`; `import` its function in #plot-def-file and call it from `main()`.

        - Nothing to register -- the script's own folder is already on the import path, so the new module is found automatically.

        - `plot` re-runs #plot-def-file whenever any `.py` file of the project folder (or its direct subfolders) changed.
      ]
    ],
    [
      #if lang == "cpp" [
        #grid(
          columns: (auto, 1fr),
          gutter: 3%,
          terminal[
            ```text
            myProject/
            ├── CMakeLists.txt
            ├── DefinePlots.cpp
            ├── HiggsPlots.cpp
            └── DetectorPlots.cpp
            ```
          ],
          terminal[
            ```text
            # CMakeLists.txt
            add_plotting_executable(definePlots
              SOURCES
                DefinePlots.cpp
                HiggsPlots.cpp
                DetectorPlots.cpp
            )
            ```
          ],
        )
        #v(0.35em)
        #[
          #code-block(
            [
              ```cpp
              // DefinePlots.cpp
              void DefineHiggsPlots(PlotManager& pm);
              void DefineDetectorPlots(PlotManager& pm);

              int main() {
                PlotManager pm("myProject");
                DefineDataSources(pm);
                DefineBasePlots(pm);
                DefineHiggsPlots(pm);
                DefineDetectorPlots(pm);
                pm.SaveProject();
              }
              ```
            ],
            [],
          )
        ]
      ] else [
        #terminal[
          ```text
          myProject/
          ├── DefinePlots.py     main(), imports the below
          ├── higgs_plots.py     DefineHiggsPlots()
          └── detector_plots.py  DefineDetectorPlots()
          ```
        ]
        #v(0.5em)
        #code-block(
          [],
          [
            ```python
            # DefinePlots.py
            from higgs_plots import DefineHiggsPlots
            from detector_plots import DefineDetectorPlots

            def main():
                pm = PlotManager("myProject")
                DefineDataSources(pm)
                DefineBasePlots(pm)
                DefineHiggsPlots(pm)
                DefineDetectorPlots(pm)
                pm.SaveProject()
            ```
          ],
        )
      ]
    ],
  )
]


#slide[
  #slide-title("Adding Data Sources")
  #grid(
    columns: (42%, 55%),
    gutter: 3%,
    [
      - A data source is a short name for one or more inputs: ROOT files, folders or lists inside them, or tables (`.csv`, ...). The plots only use this name.

      - Give several inputs as a list, or call `AddDataSource()` again with the same name. A directory adds every ROOT and table file inside it, also in subdirectories.

      - Wildcards select all matching files, and after a colon the matching folders inside them (e.g. `AO2D_*.root:DF_*`).

      - Relative paths start at the current directory, `SRC_DIR` gives paths relative to #plot-def-file. Environment variables are expanded.

      - Inputs are searched in the order they were added (files from directories or wildcards alphabetically) and the first match counts; `.MergeInputs()` reads all of them together.

      - ROOT objects made in your program can be added too; lists and TDirectories become folders.

    ],
    [
      #code-block(
        [
          ```cpp
          pm.AddDataSource("sourceA", "/path/to/file1.root");

          pm.AddDataSource("sourceF", "/path/to/file6.root:dir/or/list");

          pm.AddDataSource("sourceD", {"/path/to/file4.root",
                                      "/path/to/file5.root"});

          pm.AddDataSource("sourceE", "/path/to/directory/");

          pm.AddDataSource("sourceB", SRC_DIR + "../path/file2.root");
          pm.AddDataSource("sourceC", "${HOME}/path/to/file/file3.root");

          pm.AddDataSource("sourceG", "/path/to/AO2D_*.root:DF_*");
          ```
        ],
        [
          ```python
          pm.AddDataSource("sourceA", "/path/to/file1.root")

          pm.AddDataSource("sourceB", SRC_DIR + "../path/file2.root")
          pm.AddDataSource("sourceC", "${HOME}/path/to/file/file3.root")

          pm.AddDataSource("sourceD", ["/path/to/file4.root",
                                      "/path/to/file5.root"])

          pm.AddDataSource("sourceE", "/path/to/directory/")

          pm.AddDataSource("sourceF", "/path/to/file6.root:dir/or/list")

          pm.AddDataSource("sourceG", "/path/to/AO2D_*.root:DF_*")
          ```
        ],
      )
      #code-block(
        [
          ```cpp
          auto myHist = new TH1D("myHist", "", 100, -5, 5);
          pm.AddDataSource("sourceH", myHist);

          auto myGraph = new TGraph();
          myGraph->SetName("myGraph"); // graph needs a name!
          auto myFunc = new TF1("myFunc", "gaus", -5, 5);
          pm.AddDataSource("sourceH", {myGraph, myFunc});
          ```
        ],
        [
          ```python
          import ROOT
          myHist = ROOT.TH1D("myHist", "", 100, -5, 5)
          pm.AddDataSource("sourceH", myHist)

          myGraph = ROOT.TGraph()
          myGraph.SetName("myGraph")  # graph needs a name!
          myFunc = ROOT.TF1("myFunc", "gaus", -5, 5)
          pm.AddDataSource("sourceH", [myGraph, myFunc])
          ```
        ],
      )

    ],
  )
]

#slide[
  #slide-title("Remote and HEPData Inputs")
  #grid(
    columns: (42%, 55%),
    gutter: 3%,
    [
      - An input can be a remote ROOT file (`root://`, `https://`, `alien://`). It is read through ROOT, with folders inside it, and with wildcards and directories where the server lists them. Tables are read from local files only.

      - `srp cache on` keeps local copies of remote files: each is copied whole when it is first read and again when it changed on the server, so later runs read it locally.

      - A record of hepdata.net is an input as well: `hepdata:` with its INSPIRE id or record number. It is downloaded once (with `curl`), in its latest version unless one is named.

      - Each table of a record is a folder: `y1` is its first dependent variable with the total errors, `y1_<label>` the same with one error source -- a histogram for a binned table with symmetric errors, a graph otherwise.
    ],
    [
      #code-block(
        [
          ```cpp
          pm.AddDataSource("remote", "root://host//path/to/file.root");
          pm.AddDataSource("remoteDir", "https://host/path/file.root:dir");

          pm.AddDataSource("published", "hepdata:ins1419244");
          pm.AddDataSource("oneTable", "hepdata:ins1419244:Table 1");
          pm.AddDataSource("version2", "hepdata:ins1419244v2");
          pm.AddDataSource("downloaded", "hepdata:/path/to/table.root");

          plot[1].AddData("Table 1/y1", "published", "total errors");
          plot[1].AddData("Table 1/y1_stat", "published", "stat. errors");
          ```
        ],
        [
          ```python
          pm.AddDataSource("remote", "root://host//path/to/file.root")
          pm.AddDataSource("remoteDir", "https://host/path/file.root:dir")

          pm.AddDataSource("published", "hepdata:ins1419244")
          pm.AddDataSource("oneTable", "hepdata:ins1419244:Table 1")
          pm.AddDataSource("version2", "hepdata:ins1419244v2")
          pm.AddDataSource("downloaded", "hepdata:/path/to/table.root")

          plot[1].AddData("Table 1/y1", "published", "total errors")
          plot[1].AddData("Table 1/y1_stat", "published", "stat. errors")
          ```
        ],
      )
      #v(0.5em)
      #terminal(size: 15pt)[
        #let note(body) = text(fill: gray, size: 0.85em, body)
        #grid(
          columns: (auto, 1fr),
          row-gutter: 0.6em,
          align: (left, right),
          [#prompt srp print hepdata:ins1419244], note[the data names of its tables],
          [#prompt srp cache on], note[copies in the config folder],
          [#prompt srp cache on /scratch/me], note[copies in /scratch/me/SciRooPlot],
          [#prompt srp cache off], note[read from the server again],
        )
      ]
    ],
  )
]

#slide[
  #slide-title("Finding Data in an Input")
  #let found(body) = text(fill: accent-color, weight: "bold", body)
  #let order(n) = text(fill: main-color, weight: "bold")[#n]
  #grid(
    columns: (47%, 50%),
    gutter: 3%,
    [
      #terminal(size: 15pt)[
        #show raw: set text(size: 1.25em)
        #grid(
          columns: (auto, 1fr),
          row-gutter: 0.55em,
          align: (left, right),
          raw("file.root"), found(raw("AddData(\"h\", \"src\")")),
          raw("├─ h"), [#order[1] taken if it exists here],
          raw("├─ dirA/"), [#order[2] else dirA, completely:],
          raw("│  ├─ x"), [],
          raw("│  └─ sub/"), [#order[3] its sub-folder],
          raw("│     └─ h"), found[← found: dirA/sub/h],
          raw("└─ dirB/"), [not reached],
          raw("   └─ h"), [],
        )
      ]
      #v(0.6em)
      - The current folder is searched first, then its sub-folders and lists one after the other in stored order -- each completely, including its own sub-folders (depth-first). The first match counts, always the same one.

      - A name that exists more than once: give the path, `AddData("dirB/h", "src")`, or restrict the source, `AddData("h", "src:dirB")`.

      - A path always goes through folders and lists: a histogram of the same name does not block it.
    ],
    [
      #card("Names", main-color, title-size: 20pt, width: 100%)[
        #set text(size: 15pt)
        Directories: the key name (newest cycle; older cycles of a folder or list are not searched) -- lists and folders: the object name -- maps: the key.
      ]
      #v(0.3em)
      #card("Containers", main-color, title-size: 20pt, width: 100%)[
        #set text(size: 15pt)
        Directories, `TList`, `THashList`, `TObjArray`, `TOrdCollection`, `TSortedList`, `THashTable`, `TMap`, `TClonesArray`, `TFolder`, `THStack`, `TMultiGraph` and classes derived from them -- nested in any combination.
      ]
      #v(0.3em)
      #card("Data", main-color, title-size: 20pt, width: 100%)[
        #set text(size: 15pt)
        Histograms and profiles (1D--3D, `THnSparse` via projections), graphs (incl. `TGraph2D`), `TF1`/`TF2`/`TF3`, `TEfficiency`, trees and RNTuples, tables.
      ]
      #v(0.3em)
      #card("Not readable", accent-color, title-size: 20pt, width: 100%)[
        #set text(size: 15pt)
        Classes without a loaded dictionary (a warning tells you), objects without a name (e.g. `TObjString`).
      ]
    ],
  )
]

#slide[
  #slide-title("Data Sources with Several Inputs")
  #let found(body) = text(fill: accent-color, weight: "bold", body)
  #let order(n) = text(fill: main-color, weight: "bold")[#n]
  #grid(
    columns: (52%, 45%),
    gutter: 3%,
    [
      #terminal(size: 15pt)[
        #show raw: set text(size: 1.25em)
        #raw(if lang == "py" { "AddDataSource(\"src\", [\"a.root\", \"runs/*.root\"])" } else { "AddDataSource(\"src\", {\"a.root\", \"runs/*.root\"})" })
        #grid(
          columns: (auto, 1fr),
          row-gutter: 0.55em,
          align: (left, right),
          [#order[1] #raw("a.root")], raw("h, t"),
          [#order[2] #raw("runs/run1.root")], raw("t"),
          [#order[3] #raw("runs/run2.root")], raw("h, t"),
        )
        #v(0.4em)
        #grid(
          columns: (auto, 1fr),
          row-gutter: 0.55em,
          align: (left, right),
          raw("AddData(\"h\", \"src\")"), found[h of 1 (first input)],
          raw("AddData(\"t\", \"src\")"), found[t of 1 (first input)],
        )
      ]
      #v(0.4em)
      #terminal(size: 15pt)[
        #show raw: set text(size: 1.25em)
        #raw("AddDataSource(\"ao2d\", \"AO2D_*.root:DF_*\").MergeInputs()")
        #grid(
          columns: (auto, 1fr),
          row-gutter: 0.55em,
          align: (left, right),
          [#order[1] #raw("AO2D_1.root:DF_11")], raw("O2track"),
          [#order[2] #raw("AO2D_1.root:DF_12")], raw("O2track"),
          [#order[3] #raw("AO2D_2.root:DF_31")], raw("O2track"),
        )
        #v(0.4em)
        #grid(
          columns: (auto, 1fr),
          align: (left, right),
          raw("AddData(\"O2track\", \"ao2d\")"), found[chained over 1+2+3],
        )
      ]
    ],
    [
      - The inputs of a data source are searched in the order they were added; files from a directory or a wildcard come alphabetically, folders matching a wildcard (`file.root:DF_*`) in the order they appear in the file -- each folder is an input of its own.

      - Within each input the search works as on the previous slide.

      - Data of any kind is read from the first input containing the name -- fast while working on the look of a plot.

      - `.MergeInputs()` reads it from all inputs that have it at the same path: trees and RNTuples are chained, table rows appended, histograms, profiles and efficiencies added (same axes; counts only, nothing normalised). Graphs and functions stay those of the first input.

      - `"src:folder"` in `AddData` restricts the search to that folder in each input (wildcards allowed, e.g. `"results:cent_*"`); inputs without it are skipped.

      - Data that must not be merged (e.g. train and test samples) belongs into separate data sources.
    ],
  )
]

#if lang == "py" [
  #slide[
    #[]<numpy-helpers>
    #slide-title("Data from numpy and pandas")
    #grid(
      columns: (42%, 55%),
      gutter: 3%,
      [
        - `histo()`, `histo2d()`, `graph()` and `table()` build ROOT objects straight from Python data: lists, numpy arrays, pandas columns.

        - `histo()` works like `numpy.histogram`: `bins` is a number (default 100, `range` from the data if not given) or the bin edges; optional `weights`. Binned data: `histo(name, counts=c, edges=e, errors=err)`.

        - `histo2d()` works like `numpy.histogram2d`: `bins` is one number, `(nx, ny)` or `(x edges, y edges)` (default 50 x 50), `range` is `((x0, x1), (y0, y1))`.

        - `graph()` builds a `TGraphErrors`, with optional `xerr`/`yerr`.

        - `table()` turns a pandas DataFrame, a dict of arrays or a 2D array with `columns=[...]` into a tree, so `Project1D()`, `Filter()` and `Define()` work on it.

        - All of them can be passed to `AddDataSource()` directly; mismatched lengths raise an error.
      ],
      [
        #code-block(
          [],
          [
            ```python
            import numpy as np
            import pandas as pd

            values = np.random.normal(0, 1, 1000)
            weights = np.random.uniform(0.5, 1.5, 1000)
            myHist = histo("myHist", values, bins=200,
                           range=(-5.0, 5.0), weights=weights)

            xValues = np.linspace(0.0, 10.0, 10)
            yValues = np.random.rand(10)
            my2DHist = histo2d("my2DHist", xValues, yValues,
                               bins=(60, 40),
                               range=((0.0, 10.0), (-5.0, 5.0)))

            xErrors = yErrors = np.full(10, 0.1)
            myGraph = graph("myGraph", xValues, yValues,
                            xerr=xErrors, yerr=yErrors)

            df = pd.DataFrame({"pt": values ** 2, "det": "TPC"})
            myTable = table("tracks", df)

            pm.AddDataSource("sourceI",
                             [myGraph, myHist, my2DHist, myTable])
            ```
          ],
        )
      ],
    )
  ]
]

#section-slide("Building Plots", 3, [Put data on a plot and make it look the way you want.], (
  [choose a base plot and fill its pads,],
  [style data with colours, markers and palettes,],
  [add legends and text boxes.],
))

#slide[
  #slide-title("Base Plots: the Layout of a Figure")
  #let shown(name, width) = align(center)[
    #image("plots/layout_" + name + ".png", width: width)
    #v(-0.7em)
    #raw("\"" + name + "\"")
  ]
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - A base plot is the layout a plot is drawn on: its size, its panels, the margins, text sizes and line widths. Add the ones you use once per project, and name one as third argument of `Plot`.

      - `PlotManager::MakeBasePlot(name)` makes the ones that come with SciRooPlot. They all share the same text sizes, tick lengths and line widths, so different layouts look alike side by side.

      - The name is put together from its parts:
        #v(-0.2em)
        #table(
          columns: (auto, 1fr),
          stroke: none,
          inset: (x: 0pt, y: 0.3em),
          column-gutter: 1em,
          [`1d` or `2d`], [curves, or maps with a colour scale],
          [`_wide`, `_tall`], [another shape of the panels],
          [`_2x1`], [columns x rows of panels],
          [`_ratio`], [a ratio panel below (only `1d`)],
          [`_gap`], [space between the panels, each with its own axes],
        )
        #v(-0.2em)
        in this order, e.g. `1d_2x1_ratio`.
      - All of them are drawn in the #link("https://scirooplot.github.io/SciRooPlot/#layouts")[#text(fill: main-color)[layout designer]] of the website.
    ],
    [
      #code-block(
        [
          ```cpp
          pm.AddBasePlot(PlotManager::MakeBasePlot("1d_ratio"));

          // name, group and base plot
          Plot plot("myPlot", "myGroup", "1d_ratio");
          ```
        ],
        [
          ```python
          pm.AddBasePlot(PlotManager.MakeBasePlot("1d_ratio"))

          # name, group and base plot
          plot = Plot("myPlot", "myGroup", "1d_ratio")
          ```
        ],
      )
      #v(0.2em)
      #grid(
        columns: (1fr, 1fr, 1fr),
        column-gutter: 12pt,
        row-gutter: 16pt,
        align: center + bottom,
        shown("1d", 1.9in), shown("1d_ratio", 1.75in), shown("1d_2x2", 1.95in),
        shown("1d_wide", 2.4in), shown("1d_2x1", 2.6in), shown("2d", 2.1in),
      )
    ],
  )
]

#slide[
  #slide-title("Your Own Base Plot")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - *Other sizes*: give `MakeBasePlot` a `PanelLayout` with your text sizes, line widths or margins. Lengths are in pixels and hold for every panel.

      - *Other panels*: `PanelLayout`#if lang == "cpp" [ (`#include "SciRooPlot/PanelLayout.h"`)] takes the panels row by row: `Panel()`, `Gap()` for space between two of them, `Empty()` for a cell without axes. Panels that touch share their axis. Pads are numbered row by row.

      - *One more setting*: a base plot is an ordinary `Plot`. Whatever you set on it holds for all plots drawn on it. `plot[0]` sets it for all pads.

      - *Everything by hand*: a base plot can also be built from nothing, with positions and margins as fractions of the canvas (last example). You rarely need this.

      - All settings are in the #link(<appx-plot>)[#text(fill: main-color)[reference]]: `Plot`, `Pad`, `Axis` and `PanelLayout`.
    ],
    [
      #code-block(
        [
          ```cpp
          // a shipped layout with larger text and a log axis
          Plot large = PlotManager::MakeBasePlot(
            "1d", PanelLayout().SetTextSize(38));
          large.SetName("1d_large");
          large[1]['Y'].SetLog();
          pm.AddBasePlot(large);

          // three panels and a free cell, e.g. for the legend
          Plot three("three", PanelLayout({{Panel(), Panel()},
                                           {Panel(), Empty()}}));
          pm.AddBasePlot(three);
          ```
        ],
        [
          ```python
          # a shipped layout with larger text and a log axis
          large = PlotManager.MakeBasePlot(
              "1d", PanelLayout().SetTextSize(38))
          large.SetName("1d_large")
          large[1]['Y'].SetLog()
          pm.AddBasePlot(large)

          # three panels and a free cell, e.g. for the legend
          three = Plot("three", PanelLayout([[Panel(), Panel()],
                                             [Panel(), Empty()]]))
          pm.AddBasePlot(three)
          ```
        ],
      )
      #code-block(
        [
          ```cpp
          Plot plot("myBasePlot");
          plot.SetDimensions(710, 710);
          plot.SetTransparent();
          plot[0].SetMargins(0.07, 0.14, 0.12, 0.07);
          plot[0].SetDefaultMarkerSize(1.2).SetDefaultLineWidth(2.0);
          plot[0].SetDefaultTextFont(43).SetDefaultTextSize(24);
          plot[0].SetDefaultColors({kBlack, kBlue, kRed});
          plot[0]['X'].SetTitleSize(28).SetTitleOffset(1.1);
          plot[0]['Y'].SetTitleSize(28).SetTitleOffset(1.5);
          plot[1].SetPosition(0.0, 0.0, 1.0, 1.0);
          pm.AddBasePlot(plot);
          ```
        ],
        [
          ```python
          plot = Plot("myBasePlot")
          plot.SetDimensions(710, 710)
          plot.SetTransparent()
          plot[0].SetMargins(0.07, 0.14, 0.12, 0.07)
          plot[0].SetDefaultMarkerSize(1.2).SetDefaultLineWidth(2.0)
          plot[0].SetDefaultTextFont(43).SetDefaultTextSize(24)
          plot[0].SetDefaultColors([kBlack, kBlue, kRed])
          plot[0]['X'].SetTitleSize(28).SetTitleOffset(1.1)
          plot[0]['Y'].SetTitleSize(28).SetTitleOffset(1.5)
          plot[1].SetPosition(0.0, 0.0, 1.0, 1.0)
          pm.AddBasePlot(plot)
          ```
        ],
      )
    ],
  )
]


#slide[
  #slide-title("Adding Data")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - `AddData(name, source, label)` puts data on a pad. It works the same for every type of data listed here. The label is the text in the legend.

      - The name is enough: the folders and lists of the files are searched for it. If a name exists more than once, write its path in front.

      - One plot can show data from any number of data sources.

      - *The first data decides the range of the axes*, and what lies beyond it is cut off. Add the data with the largest range first, mark it with `SetDefinesFrame()`, or set the range yourself with `plot[1]['Y'].SetRange(min, max)`.

      - `AddRatio(numerator, denominator)` divides two data. If their bins or points differ, the denominator is interpolated.
    ],
    [
      #card(
        "Supported types",
        main-color,
        [
          - Histograms (`TH1`, `TH2`, `TH3`, `THn`, `THnSparse`)
          - Profiles (`TProfile`, `TProfile2D`, `TProfile3D`)
          - Graphs (`TGraph`, `TGraph2D`)
          - Functions (`TF1`, `TF2`, `TF3`)
          - Efficiencies (`TEfficiency`)
          - Trees (`TTree`, `RNTuple`)
          - Tables (`.csv`, `.dat`, `.txt`, `.tsv`, `.tab`)
        ],
      )
      #code-block(
        [
          ```cpp
          plot[1].AddData("myGraph", "sourceA");
          plot[1].AddData("myFunc", "sourceA");
          plot[1].AddData("path/to/myHist", "sourceB");

          plot[1].AddData("largerHisto", "sourceB")
                          .SetDefinesFrame();

          plot[1].AddRatio({"numDataName", "sourceA"},
                           {"denomDataName", "sourceB"});
          ```
        ],
        [
          ```python
          plot[1].AddData("myGraph", "sourceA")
          plot[1].AddData("myFunc", "sourceA")
          plot[1].AddData("path/to/myHist", "sourceB")

          plot[1].AddData("largerHisto", "sourceB") \
                 .SetDefinesFrame()

          plot[1].AddRatio(["numDataName", "sourceA"],
                           ["denomDataName", "sourceB"])
          ```
        ],
      )
    ],
  )
]

#slide[
  #slide-title("Data Appearance")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - Write the settings right behind `AddData()`, one after the other. To change data added before, `plot[1](n)` is the `n`-th data of pad 1.

      - `SetDrawOption()` chooses how the data is drawn. It takes a readable alias such as `points` or `band` (below), or one of ROOT's option strings such as `"E1"`.

      - A *template* says once how one kind of data looks: a `Data()` with settings but without a name. `model("name")` then gives the data with that look, in every plot.

      - All settings are in the #link(<appx-data>)[#text(fill: main-color)[reference]], all aliases as pictures on the #link("https://scirooplot.github.io/SciRooPlot/#options")[#text(fill: main-color)[website]].

      #v(0.2em)
      #grid(
        columns: (1fr, 1fr, 1fr),
        column-gutter: 8pt,
        row-gutter: 8pt,
        align: center,
        ..("points", "hist", "curve", "area", "band", "boxes").map(name => [
          #image("plots/option_" + name + ".png", width: 1.2in)
          #v(-0.8em)
          #raw(name)
        ]),
      )
    ],
    [
      #code-block(
        [
          ```cpp
          plot[1].AddData("h", "sourceA").SetDrawOption("HIST");
          plot[1].AddData("h", "sourceA").SetDrawOption(points);

          // modify data appearance later
          plot[1](1).SetColor(kRed);
          plot[1](2).SetMarkerStyle(kOpenCircle);

          Data model = Data()
            .SetDataSource("sourceA")
            .SetDrawOption(curve)
            .SetLineStyle(kDashDotted)
            .SetLineWidth(4.0)
            .SetLineColor(kOrange);

          // reuse as template: model("name") gives the data
          plot[1].AddData(model("graph1"));
          plot[1].AddData(model("graph2"), "label").SetColor(kBlue);

          plot[1].AddRatio(model("h1"), Data("h2", "sourceB"));
          ```
        ],
        [
          ```python
          plot[1].AddData("h", "sourceA").SetDrawOption("HIST")
          plot[1].AddData("h", "sourceA").SetDrawOption(points)

          # modify data appearance later
          plot[1](1).SetColor(kRed)
          plot[1](2).SetMarkerStyle(kOpenCircle)

          model = (Data()
              .SetDataSource("sourceA")
              .SetDrawOption(curve)
              .SetLineStyle(kDashDotted)
              .SetLineWidth(4.0)
              .SetLineColor(kOrange))

          # reuse as template: model("name") gives the data
          plot[1].AddData(model("graph1"))
          plot[1].AddData(model("graph2"), "label").SetColor(kBlue)

          plot[1].AddRatio(model("h1"), Data("h2", "sourceB"))
          ```
        ],
      )
    ],
  )
]

#slide[
  #slide-title("Default Colours and Palettes")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - Data without a colour of its own takes the next one from a list. SciRooPlot brings a list that is readable for colour-blind people and in grey print. Set your own for a pad with `SetDefaultColors()`, on a base plot for all your figures.

      - Marker and line styles have such lists too. A list that is used up starts again.

      - Instead of a list, give a gradient: some colours and their places between 0 and 1. The data is spread evenly over it, good for a series such as energies or times.

      - The same gradient, or one of ROOT's palettes, colours 2D histograms.

      #v(0.3em)
      #grid(
        columns: (1fr, 1fr),
        column-gutter: 12pt,
        align: center,
        ..(("list", "a list"), ("gradient", "a gradient")).map(((name, caption)) => [
          #image("plots/colors_" + name + ".png", width: 2.6in)
          #v(-0.6em)
          #text(size: 14pt, fill: muted)[#caption]
        ]),
      )
    ],
    [
      #code-block(
        [
          ```cpp
          // the data takes these in turn
          vector<color_t> colors = {kBlue, kRed, kGreen+2};
          vector<int16_t> styles = {kFullCircle, kOpenSquare};
          plot[1].SetDefaultColors(colors);
          plot[1].SetDefaultMarkerStyles(styles);

          // a gradient: red, green, blue, position
          vector<std::tuple<float, float, float, float>> rainbowColors =
          { {0.0, 0.0, 1.0, 0.0},   // blue
            {0.0, 1.0, 1.0, 0.25},  // cyan
            {0.0, 1.0, 0.0, 0.5},   // green
            {1.0, 1.0, 0.0, 0.75},  // yellow
            {1.0, 0.0, 0.0, 1.0}    // red
          };
          plot[1].SetDefaultColors(rainbowColors);

          // the same gradient for a 2D histogram
          plot[1].SetPalette(rainbowColors);

          // or one of ROOT's palettes
          plot[1].SetPalette(kBird);
          ```
        ],
        [
          ```python
          # the data takes these in turn
          colors = [kBlue, kRed, kGreen+2]
          styles = [kFullCircle, kOpenSquare]
          plot[1].SetDefaultColors(colors)
          plot[1].SetDefaultMarkerStyles(styles)

          # a gradient: red, green, blue, position
          rainbowColors = [
              (0.0, 0.0, 1.0, 0.0),   # blue
              (0.0, 1.0, 1.0, 0.25),  # cyan
              (0.0, 1.0, 0.0, 0.5),   # green
              (1.0, 1.0, 0.0, 0.75),  # yellow
              (1.0, 0.0, 0.0, 1.0),   # red
          ]
          plot[1].SetDefaultColors(rainbowColors)

          # the same gradient for a 2D histogram
          plot[1].SetPalette(rainbowColors)

          # or one of ROOT's palettes
          plot[1].SetPalette(kBird)
          ```
        ],
      )
    ],
  )
]

#slide[
  #slide-title("Legends and Text")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - Legend entries are generated automatically and look like their data by default.

      - Labels can hold numbers of the data, filled in when the plot is drawn, e.g. `"mean <mean[.2f]> cm"`: `<name>`, `<title>`, `<entries>`, `<integral>`, `<maximum>`, `<minimum>`, `<mean>`, `<stddev>`, `<median>`, `<scale>`, `<date>`, `<par(Sigma)>`, `<parerr(Sigma)>`, `<chi2>`, `<ndf>` (printf formats: `<mean[.2f]>`; in an x range: `<integral(2,5)>`), `<source>`, `<projection>`, `<selection>`; texts: `<mean:2>`.

      - Several legends can coexist, numbered from 1 in the order they're added; `SetLegend(n)` assigns data to one, e.g. `SetLegend(2)`.

      - Without a position, a legend or text finds a free corner by itself. Name a corner (`top_left`, `top_right`, `bottom_left`, `bottom_right`) or give the position: the upper left corner of the box, as fractions of the frame.

      - `SetLegendEntry(LegendEntry()...)` on the data styles its row; `AddEntry(label)` adds a row of its own (no label: an empty line), at the end or placed with `AtTop()`, `BeforeData(n)`, `AfterData(n)`.

      - Multi-line text: a list of lines (#if lang == "py" [`["a", "b"]`] else [`{"a", "b"}`]) or one string with newlines; `SetLineSpacing()` sets the gap.
    ],
    [
      #code-block(
        [
          ```cpp
          plot[1].AddData("h1", "input", "Data");
          plot[1].AddData("f1", "input", "Fit");
          plot[1].AddData("g1", "input", "Graph").SetLegend(2);

          // legend 1 ("Data", "Fit"): upper left corner in the frame
          plot[1].AddLegend(0.68, 0.8);
          // legend 2 ("Graph")
          plot[1].AddLegend(0.06, 0.2);

          plot[1].GetLegend(2)
                 .AddEntry("Best fit")
                 .SetSymbolElements("L").SetLine(kSolid, 2.0, kRed);

          // auto-placed: best-fitting or given corner
          plot[1].AddLegend();
          plot[1].AddLegend(top_right);

          plot[1].AddText(0.04, 0.9, "Work in progress");
          plot[1].AddText({"first line", "second line"});
          ```
        ],
        [
          ```python
          plot[1].AddData("h1", "input", "Data")
          plot[1].AddData("f1", "input", "Fit")
          plot[1].AddData("g1", "input", "Graph").SetLegend(2)

          # legend 1 ("Data", "Fit"): upper left corner in the frame
          plot[1].AddLegend(0.68, 0.8)
          # legend 2 ("Graph")
          plot[1].AddLegend(0.06, 0.2)

          plot[1].GetLegend(2) \
                 .AddEntry("Best fit") \
                 .SetSymbolElements("L").SetLine(kSolid, 2.0, kRed)

          # auto-placed: best-fitting or given corner
          plot[1].AddLegend()
          plot[1].AddLegend(top_right)

          plot[1].AddText(0.04, 0.9, "Work in progress")
          plot[1].AddText(["first line", "second line"])
          ```
        ],
      )
    ],
  )
]

#section-slide("Processing Data", 4, [Transform data on the fly instead of in your analysis code.], (
  [normalize, rebin and scale histograms,],
  [project multidimensional data and read trees and tables,],
  [build ratios and use the interactive tricks.],
))

#slide[
  #slide-title("Modifying Data")
  #grid(
    columns: (47%, 50%),
    gutter: 3%,
    [
      - `Scale(factor)` multiplies the values. `Normalize()` picks the factor so that the sum of the bins is 1, `NormalizeToMaximum()` so that the highest bin is 1, `NormalizeArea()` so that the area (contents times bin widths) is 1.

      - `DivideBinWidth()` divides the contents by the bin widths. `Density()` also scales the area to 1: a probability density from counts. Data already divided by the bin widths (e.g. dN/dpT) needs `NormalizeArea()` instead.

      - `RebinX(n)` merges `n` neighbouring bins, `RebinX(edges)` all bins between new edges, which have to be edges of the input. Also for `Y` and `Z`; histograms only.

      - `Cumulative()` replaces the histogram with its running sum, low to high; pass `false` for a high-to-low sum. 1D histograms only.

      - `Smooth(n)` applies ROOT's smoothing `n` times.

      - `ScaleX()` / `ScaleY()` / `ScaleZ()` rescale the axis itself (e.g. a unit conversion).

      - The order in which you write them does not matter. They are always applied like this: scale the axis, rebin, divide by the bin width, smooth, normalize, running sum, `Scale()` and `NormalizeToMaximum()`.
    ],
    [
      #code-block(
        [
          ```cpp
          // Merge bin pairs, scale the sum of the bins to 1
          plot[1].AddData("h", "sourceA")
                 .RebinX(2)
                 .Normalize();
          // 30% of the frame free above the data (legend)
          plot[1]['Y'].SetRoomAboveMax(0.3);

          // Running sum (low -> high), with the x axis in MeV
          plot[1].AddData("h2", "sourceA")
                 .ScaleX(1000.0)
                 .Cumulative();

          // dN/dpT-style density: content divided by bin width
          plot[1].AddData("h3", "sourceA")
                 .DivideBinWidth();
          ```
        ],
        [
          ```python
          # Merge bin pairs, scale the sum of the bins to 1
          plot[1].AddData("h", "sourceA") \
                 .RebinX(2) \
                 .Normalize()
          # 30% of the frame free above the data (legend)
          plot[1]['Y'].SetRoomAboveMax(0.3)

          # Running sum (low -> high), with the x axis in MeV
          plot[1].AddData("h2", "sourceA") \
                 .ScaleX(1000.0) \
                 .Cumulative()

          # dN/dpT-style density: content divided by bin width
          plot[1].AddData("h3", "sourceA") \
                 .DivideBinWidth()
          ```
        ],
      )
    ],
  )
]


#slide[
  #slide-title("Projecting and Profiling Multidimensional Data")
  #grid(
    columns: (47%, 50%),
    gutter: 3%,
    [
      - Existing multidimensional histograms can be projected directly when adding them to a plot.

      - Standard projections (`ProjectX()`, `ProjectY()`, ...) are available for 2D and 3D histograms.

      - Projections can be restricted to selected ranges of the remaining axes, given as axis values or -- with `bin_numbers` as last argument -- as bin numbers.

      - The generic `Project(dims, ranges)` function supports arbitrary-dimensional histograms: `dims` lists the axes to keep (in order), `ranges` restricts any other axis via `(axis, low, high)` tuples.

      - One- and two-dimensional profiles can be created analogously from multidimensional histograms.

      - The same functionality is available for numerator and denominator of ratios.
    ],
    [
      #code-block(
        [
          ```cpp
          // Standard projection of a 2D histogram
          plot[1].AddData("my2DHist", "input")
                 .ProjectX();

          // Restrict Y to values from 20 to 80 before projecting
          plot[1].AddData("my2DHist", "input")
                 .ProjectX(20, 80);

          // Generic N-dim projection: keep axes 2 and 0
          // (in that order); restrict axis 1 to [20, 80]
          // and axis 3 to [10, 40]
          plot[1].AddData("myNDHist", "input")
                 .Project({2, 0}, {{1, 20, 80}, {3, 10, 40}});

          // Profile of a 2D histogram: <Y> as a function of X
          plot[1].AddData("my2DHist", "input")
                 .ProfileX();

          // Profile: mean of axis 3 along axis 2; axis 0 within [10, 50]
          plot[1].AddData("myNDHist", "input")
                 .Profile(3, {2}, {{0, 10, 50}});
          ```
        ],
        [
          ```python
          # Standard projection of a 2D histogram
          plot[1].AddData("my2DHist", "input").ProjectX()

          # Restrict Y to values from 20 to 80 before projecting
          plot[1].AddData("my2DHist", "input").ProjectX(20, 80)

          # Generic N-dim projection: keep axes 2 and 0
          # (in that order); restrict axis 1 to [20, 80]
          # and axis 3 to [10, 40]
          plot[1].AddData("myNDHist", "input") \
                 .Project([2, 0], [[1, 20, 80], [3, 10, 40]])

          # Profile of a 2D histogram: <Y> as a function of X
          plot[1].AddData("my2DHist", "input").ProfileX()

          # Profile: mean of axis 3 along axis 2; axis 0 within [10, 50]
          plot[1].AddData("myNDHist", "input") \
                 .Profile(3, [2], [[0, 10, 50]])
          ```
        ],
      )
    ],
  )
]


#slide[
  #slide-title("Processing Tree and Table Data")
  #grid(
    columns: (50%, 45%),
    gutter: 5%,
    [
      - Trees, RNTuples and text tables (`.csv`, `.txt`, `.dat`, `.tsv`, `.tab`) are used in the same way: by the names of their columns.

      - `Project1D()` fills a histogram from a column, `Profile1D()` draws the mean of one column against another, `Scatter()` draws points from two columns.

      - Without binning, 100 bins over the range of the data are used. Give the number of bins, the range or the edges to choose it.

      - `Filter()` selects rows, `Define()` adds a computed column. Expressions are written in C++ with the column names, also in Python.

      - `Join()` adds the columns of another tree, row by row or matched by up to two integer key columns, `JoinByIndex()` at the row an index column holds (rows without a match are skipped, or kept with `keepUnmatched`).

      - `Entries(n)` reads only the first `n` rows, for a quick look at a large file.
    ],
    [
      #code-block(
        [
          ```cpp
          // Histogram projection
          plot[1].AddData("myTree", "input")
                 .Project1D({"pt", 100})
                 .Filter("eta > 0");

          // Profile
          plot[1].AddData("myTree", "input")
                 .Profile1D("eta", "pt");     // <pt> vs eta

          // Scatter plot using arbitrary expressions
          plot[1].AddData("myTree", "input")
                 .Define("r", "sqrt(x*x+y*y)")
                 .Scatter("r", "z")
                 .Filter("abs(z) < 5");

          // Add the event columns to each track (by key)
          plot[1].AddData("tracks", "input")
                 .Join("events", {"run", "event"})
                 .Profile1D("centrality", "pt");

          // CSV tables are handled identically
          plot[1].AddData("myData", "input")
                 .Scatter("a", "b");
          ```
        ],
        [
          ```python
          # Histogram projection
          plot[1].AddData("myTree", "input") \
                 .Project1D(("pt", 100)) \
                 .Filter("eta > 0")

          # Profile
          plot[1].AddData("myTree", "input") \
                 .Profile1D("eta", "pt")  # <pt> vs eta

          # Scatter plot using arbitrary expressions
          plot[1].AddData("myTree", "input") \
                 .Define("r", "sqrt(x*x+y*y)") \
                 .Scatter("r", "z") \
                 .Filter("abs(z) < 5")

          # Add the event columns to each track (by key)
          plot[1].AddData("tracks", "input") \
                 .Join("events", ["run", "event"]) \
                 .Profile1D("centrality", "pt")

          # CSV tables are handled identically
          plot[1].AddData("myData", "input") \
                 .Scatter("a", "b")
          ```
        ],
      )
    ],
  )
]


#slide[
  #slide-title("Ratios in Detail")
  #grid(
    columns: (45%, 50%),
    gutter: 5%,
    [
      - Ratios combine a numerator and a denominator into a single `Ratio` object via `AddRatio()`.

      - Numerator and denominator are given as #if lang == "py" [`[name, source]`] else [`{name, source}`] or as complete `Data` objects, e.g. from a template (`model("name")`); their projections and modifiers act on the inputs, the ratio takes the appearance of the numerator. A predefined `Ratio(numerator, denominator)` can be added as well.

      - Use `SetCorrelated()` when the numerator is a sub-sample of the denominator (e.g. a selection vs. its parent sample) -- this applies binomial error propagation instead of treating the two as independent.

      - Modifiers (`RebinX()`, `Scale()`, `Normalize()`, `Smooth()`, `Cumulative()`, ...) act on the ratio itself by default. `Numer()`, `Denom()` and `Both()` switch them to the inputs, applied before dividing; `Result()` switches back.

      - `Both().Normalize()` normalizes both terms to unity before dividing -- useful for comparing shapes rather than absolute yields.
    ],
    [
      #code-block(
        [
          ```cpp
          plot[1].AddRatio({"h1", "sourceA"}, {"h2", "sourceB"})
                 .SetCorrelated();

          plot[1].AddRatio({"h1", "sourceA"}, {"h2", "sourceB"})
                 .Both().Normalize();

          plot[1].AddRatio({"h1", "sourceA"}, {"h2", "sourceB"})
                 .Both().RebinX(2)
                 .Denom().Smooth()
                 .Result().SetColor(kRed);
          ```
        ],
        [
          ```python
          plot[1].AddRatio(["h1", "sourceA"], ["h2", "sourceB"]) \
                 .SetCorrelated()

          plot[1].AddRatio(["h1", "sourceA"], ["h2", "sourceB"]) \
                 .Both().Normalize()

          plot[1].AddRatio(["h1", "sourceA"], ["h2", "sourceB"]) \
                 .Both().RebinX(2) \
                 .Denom().Smooth() \
                 .Result().SetColor(kRed)
          ```
        ],
      )
    ],
  )
]

// tips as cards of equal size, three per row
#let tip-grid(..tips) = layout(size => {
  let gap = 0.3in
  let width = (size.width - 2 * gap) / 3
  let bodies = tips.pos().map(((title, body)) => [
    #text(size: 20pt, weight: "bold", fill: main-color)[#title]
    #v(0.2em)
    #body
  ])
  let inset = 18pt
  let height = calc.max(..bodies.map(b => measure(block(width: width - 2 * inset, b)).height)) + 2 * inset
  grid(
    columns: (width,) * 3,
    gutter: gap,
    ..bodies.map(b => rect(width: width, height: height, inset: inset, radius: 10pt, fill: white, stroke: 1pt + hairline, b)),
  )
})

#slide[
  #slide-title("Pro Tips: In the Plot Window")
  #v(1fr)
  #tip-grid(
    ([Browse through plots], [
      - In `show` mode, browse through the matching plots with `s` (next) and `a` (previous), in the window or in the terminal.
      - Double-clicking the right or left half of the window works too; `q` closes a window, `x` all, `h` lists the keys.
      - `c` copies the plot to the clipboard, `p` saves it; `l` with the pointer on an axis switches its log scale and prints the line that sets it.
    ]),
    ([Place text and legends by hand], [
      - Double-click a text, legend or shape: its name and position are printed to the terminal.
      - Drag the box to where you want it, double-click, and copy the printed coordinates into your #plot-def-file.
      - Zoom an axis by dragging along it, double-click it: its range is printed as `SetRange(a, b)`.
    ]),
    ([Compare plots side by side], [
      - Press `d` while browsing in `show` mode to move the current plot into a window of its own next to the browsing window.
      - `plot paperPlots .+ spread` opens all matching plots at once, each in its own window.
    ]),
  )
  #v(1fr)
]

#slide[
  #slide-title("Pro Tips: Workflow")
  #v(1fr)
  #tip-grid(
    ([Edit, save, plot], [
      - No build step of your own: before plotting, `plot` rebuilds and re-runs your program when its sources changed.
      - So the loop is: change #plot-def-file, run the same `plot` command again.
    ]),
    ([Variants of a plot], [
      - Copy a finished plot and change only what differs: #if lang == "py" [`ratioPlot = Plot(plot, "ptSpectrumRatio")`] else [`Plot ratioPlot(plot, "ptSpectrumRatio")`], then e.g. `ratioPlot.SetBasePlot("1d_ratio")`.
      - In a loop this gives a whole family, e.g. one plot per multiplicity class.
    ]),
    ([Animate a series], [
      - Mode `gif+` turns all matching plots into one animation, e.g. a spectrum per multiplicity class.
      - `plot spectra multiplicity.* gif+80` shows each frame for 0.8 s, `gif+80++` loops.
    ]),
    ([Same code on every machine], [
      - Keep machine-specific paths out of the code: `srp set @current inputDir /data/run3` once on each machine.
      - The code reads it with `pm.Setting("inputDir", "/data")` and builds the input paths from it.
    ]),
    ([Share with ROOT-only colleagues], [
      - `macro` writes a ROOT macro (`.C`) per plot that redraws it without SciRooPlot.
      - `root+` collects the canvases in one ROOT file, `data` the input objects of the plots.
    ]),
    ([When a plot looks wrong], [
      - `plot <group> <name> print` prints the full definition of a plot, merged with its base plot.
      - Missing data is reported with its name and data source; `srp print <file>` lists what a file holds.
    ]),
  )
  #v(1fr)
]

// ============================================================================
// Appendix: accessor reference, generated from PlotManager.h / Plot.h / PanelLayout.h
// (C++/Python parity for these signatures is handled by the show rule near
// the top of this file.)
// ============================================================================

#section-slide("Reference", 5, [The settings on one page per class: look things up while you work.], (
  [find the setters of a class quickly,],
  [see which drawing option alias gives which ROOT option,],
  [find every method in the #link("https://scirooplot.github.io/SciRooPlot/#reference")[#text(fill: main-color)[reference of the website]].],
))

#slide[
  #[]<appx-plot>
  #slide-title("Appendix: PlotManager & Plot")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("PlotManager", (
        [`PlotManager(projectName = "")`], [Construct a manager for a named project.],
        [`AddDataSource(id, files, replace = false)`], [Register files, directories or ROOT objects (also lists, open files) under an ID (`replace`: clear the ID first).],
        [#names("SaveDataSources(file = {})", "LoadDataSources(file = {}, replace = false)")], [Save or reload the registered data sources (default: the project's file).],
        [`AddPlot(plot)` / `AddBasePlot(basePlot)`], [Register a plot, or a reusable base plot layout.],
        [`AddColorOverview(name, group, colors = {})`], [Add a plot showing the given colours (default: SciRooPlot's own) with names and indices.],
        [#names("SavePlots(name = \".+\", group = \".+\", file = {})", "LoadPlots(name = \".+\", group = \".+\", file = {})")], [Write matching plots to, or load them from, a config file.],
        [`GeneratePlots(mode = "show", name = ".+", group = ".+")`], [Generate plots matching the request in the given mode (groups include their subgroups, `group$` excludes them).],
        [`Show(plot)` / `Show(h1, h2)`], [Python: show a plot, or data without a definition, in a notebook or a window.],
        [`ListPlots()`], [Print all registered plots.],
        [#names("ClearDataBuffer()", "ClearCanvasRegistry()")], [Free the buffered input data, or clear the cache of already-generated canvases.],
        [`SetOutputDirectory(path)`], [Set the output directory for generated files.],
        [`SetDataRootFile(fileName)`], [Name of the ROOT file written in mode `data` (default: `Data.root`).],
        [`Setting(name, default, description = "", choices = {})`], [Declare a setting and get the value given via `srp set <project> <name> <value>`.],
        [`SaveProject()`], [Persist the current project to disk.],
      ), text-size: 11pt)
    ],
    [
      #api-section("Plot", (
        [`Plot(name, group = "", basePlot = {})`], [Create a plot in a figure group, optionally from a base plot.],
        [`Plot(other, name, group = {})`], [Copy `other` under a new name (and optionally a new group).],
        [`plot[padID]` / `GetPad(padID)`], [Access a pad by index.],
        [#names("base + plot", "base += plot")], [Put `plot` on top of `base`: its name, group, base plot and every setting it defines win (how base plots are applied).],
        [#names("SetName(name)", "SetGroup(group)", "AppendGroup(subgroup)")], [Rename the plot, reassign its figure group, or append a subgroup path.],
        [`SetDescription(description)`], [What the plot shows, in a sentence (listed by mode `list`).],
        [`SetBasePlot(name)`], [Apply a base plot layout by name.],
        [#names("SetDimensions(width, height, fixAspectRatio = false)", "SetWidth(width)", "SetHeight(height)", "SetFixAspectRatio(fixAspectRatio = true)")], [Set canvas dimensions (in pixels), all at once or individually.],
        [`ShareAxis(axis, pads)`], [The pads share range, log scale and time format of the axis (touching panels do by default).],
        [#names("SetFill(style, color, alpha = 1)", "SetFillColor(color)", "SetFillStyle(style)", "SetFillAlpha(alpha)")], [Configure plot background fill, all at once or individually.],
        [`SetTransparent()`], [Make the plot background transparent.],
      ), text-size: 11.5pt)
    ],
  )
]

#slide[
  #slide-title("Appendix: Base Plots & PanelLayout")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Base plots", (
        [`PlotManager::MakeBasePlot(name = "1d")`], [Base plots with consistent layout, named `<type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap]` (type `1d` or `2d`, ratio only `1d`), e.g. `1d_ratio`, `2d`, `1d_3x1`, `1d_2x1_ratio`.],
        [`PlotManager::MakeBasePlot(name, sizes)`], [The same with the lengths of the `PanelLayout` `sizes` (text sizes, line width, margins, ...), equal in all panels.],
        [`Plot(name, layout)`], [Base plot from a `PanelLayout`, its lengths kept equal in every panel.],
        [#names(if lang == "py" { "PanelLayout(rows = [[Panel()]])" } else { "PanelLayout(rows = {{Panel()}})" }, "PanelLayout(sizes, rows)")], [Panels in rows (top to bottom), or the same lengths with other panels.],
        [#names("Panel(width = 1, height = 1)", "Panel().ColorScale()", "ColorScale()", "Gap()", "Empty()", "Hole()")], [A panel (in units of the standard panel), with room for a colour scale; a cell with one colour scale for the panels sharing z; a gap between independent panels; a cell without axes (a pad for texts); a blank cell without a pad.],
      ), text-size: 11.5pt)
    ],
    [
      #api-section("PanelLayout lengths (pixels of the plot at scale 1)", (
        [#names("SetPanelSize(px)", "SetMargins(top, bottom, left, right)", "SetColorScaleMargin(px)", "SetPanelSpacing(px)")], [Standard panel (638), space around the panels (32, 118, 118, 32), for the colour scale (268), between touching panels (0).],
        [#names("SetTextSize(px)", "SetTitleSize(px)", "SetTickLength(px)", "SetLabelOffset(px)", "SetXTitleOffset(px)", "SetYTitleOffset(px)", "SetZTitleOffset(px)", "SetLineWidth(w)", "SetMarkerSize(s)")], [Text (31.52), axis titles (39.4), ticks (19.15), labels from the axis (3.94), titles from the axis (x 63.04, y and z automatic), ROOT line width (5) and marker size (1.4).],
      ), text-size: 11.5pt)
    ],
  )
]

#slide[
  #[]<appx-pad>
  #slide-title("Appendix: Pad (1/2) – Adding Content")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Accessing pad content", (
        [`pad['X']` / `GetAxis(axis)`], [Access an axis object ('X', 'Y', 'Z').],
        [`pad(dataID)` / `GetData(dataID)`], [Access a `Data` object by index.],
        [`GetLegend(legendID)` / `GetText(textID)`], [Retrieve a previously added legend or text box.],
      ))
      #v(0.6em)
      #api-section("Text, legends & reference lines", (
        [#names("AddText(xPos, yPos, text)", "AddText(placement, text)", "AddText(text)")], [Add a text box at a fixed position (upper left corner, fractions of the frame), close to a given corner, or auto-placed.],
        [#names("AddLegend(xPos, yPos, title = {})", "AddLegend(placement, title = {})", "AddLegend(title = {})")], [Add a legend, the same ways.],
        [`SetRefFunc(function)`], [Draw a reference function (e.g. `"1"`) behind the data; returns it for styling.],
        [`SetFrame(name, dataset)`], [Take the frame from an input that is not drawn.],
      ))
    ],
    [
      #api-section("Adding content", (
        [`AddData(name, dataset, label = {})`], [Add data looked up by name from a registered source.],
        [`AddData(data, label = {})`], [Add a complete `Data` object, e.g. `Data(name, dataSource)` or `model(name)`.],
        [`AddFunction(function, label = {})`], [Add a `TF1`-style function expression.],
        [`AddPoints(x, y, label = {})`], [Add points from separate X/Y arrays, or (x, y) pairs.],
        [`AddLine`, `AddArrow`, `AddVerticalLine`, `AddRegionX`, ...], [Add a shape: drawn, but not data (no legend row, not in the ranges).],
        [`AddRatio(numerator, denominator, label = {})`], [Add a ratio of two `Data` objects (or `{name, source}`); it takes the appearance of the numerator.],
        [`AddRatio(ratio, label = {})`], [Add a predefined `Ratio(numerator, denominator)`.],
        [`AddRatio(numName, numSource, denomName, denomSource, label = {})`], [Shorthand for a ratio of two named data.],
      ))
    ],
  )
]

#slide[
  #slide-title("Appendix: Pad (2/2) – Position & Palette")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Position & view", (
        [`SetPosition(xlow, ylow, xup, yup)`], [Set the pad's position within the canvas.],
        [`SetMargins(top, bottom, left, right)`], [Set all four margins at once.],
        [#names("SetTopMargin(top)", "SetBottomMargin(bottom)", "SetLeftMargin(left)", "SetRightMargin(right)")], [Set an individual margin.],
        [`SetView(theta, phi)`], [Set the 3D viewing angles.],
        [`SetRedrawAxes(redraw = true)`], [Redraw axes on top of the drawn data.],
      ))
    ],
    [
      #api-section("Palette & background", (
        [`SetPalette(palette)`], [Use a predefined ROOT palette (e.g. `kBird`).],
        [`SetPalette(rgbEndpoints, alpha = {}, nColors = {})`], [Define a custom colour-gradient palette.],
        [#names("SetFill(style, color, alpha = 1)", "SetFillColor(color)", "SetFillStyle(style)", "SetFillAlpha(alpha)")], [Configure pad background fill.],
        [`SetTransparent()` / `SetFrameTransparent()`], [Make the pad, or its frame, transparent.],
        [#names("SetFrameFill(style, color, alpha = 1)", "SetFrameFillColor(color)", "SetFrameFillStyle(style)", "SetFrameFillAlpha(alpha)")], [Configure the frame's fill.],
        [#names("SetFrameBorder(style, width, color, alpha = 1)", "SetFrameBorderColor(color)", "SetFrameBorderStyle(style)", "SetFrameBorderWidth(width)", "SetFrameBorderAlpha(alpha)")], [Configure the frame's border.],
      ))
    ],
  )
]

#slide[
  #slide-title("Appendix: Pad Default Styling")
  - These set the fallback style applied to newly added data unless overridden per `Data` object -- see the "Default Colours and Palettes" slide for usage.
  #v(0.6em)
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Cyclic defaults (lists)", (
        [`SetDefaultColors(colors)`], [Cyclic colour list for the markers, lines and fills of the data.],
        [`SetDefaultMarkerColors(colors)`], [Cyclic marker colour list.],
        [`SetDefaultMarkerStyles(styles)`], [Cyclic marker style list.],
        [`SetDefaultLineColors(colors)`], [Cyclic line colour list.],
        [`SetDefaultLineStyles(styles)`], [Cyclic line style list.],
        [`SetDefaultFillColors(colors)`], [Cyclic fill colour list.],
        [`SetDefaultFillStyles(styles)`], [Cyclic fill style list.],
        [Any `SetDefault*Colors()` above], [Also accepts `(rgbEndpoints, alpha = {}, nColors = {})` for a continuous gradient instead of a list.],
      ))
    ],
    [
      #api-section("Scalar defaults & draw options", (
        [#names("SetDefaultTextSize(size)", "SetDefaultTextColor(color)", "SetDefaultTextAlpha(alpha)", "SetDefaultTextFont(font)")], [Default text styling applied pad-wide.],
        [#names("SetDefaultMarkerAlpha(alpha)", "SetDefaultMarkerSize(size)")], [Default marker transparency/size.],
        [#names("SetDefaultLineAlpha(alpha)", "SetDefaultLineWidth(width)")], [Default line transparency/width.],
        [`SetDefaultAlpha(alpha)`], [Default transparency for marker, line, *and* fill together.],
        [`SetDefaultFillAlpha(alpha)`], [Default fill transparency only.],
        [#names("SetDefaultCandleBoxRange(range)", "SetDefaultCandleWhiskerRange(range)")], [Box and whisker range of candle plots.],
        [#names("SetDefaultBoxCoordinates(coordinates)", "SetDefaultShapeCoordinates(coordinates)")], [Coordinate system of the boxes and of the shapes that set none (`pad_coordinates`, `frame_coordinates`, `user_coordinates`).],
      ))
    ],
  )
]

#slide[
  #[]<appx-axis>
  #slide-title("Appendix: Axis")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Range, Ticks & Color", (
        [`SetTitle(title)`], [Axis title.],
        [#names("SetRange(min, max)", "SetMinRange(min)", "SetMaxRange(max)", "SetRange()")], [Set the axis range, fully or partially, or remove it.],
        [#names("SetRoomAboveMax(frameFraction)", "SetRoomBelowMin(frameFraction)")], [Keep this fraction of the frame free beyond the drawn data (e.g. for a legend).],
        [`SetColor(color)`], [Colour of the axis line, ticks, labels and title.],
        [#names("SetAxisColor(color)", "SetAxisAlpha(alpha)")], [Axis line colour or transparency.],
        [#names("SetNumDivisions(n)", "SetMaxDigits(n)", "SetTickLength(len)")], [Tick divisions, max digits before scientific notation, and tick length.],
        [#names("SetLog(isLog = true)", "SetGrid(isGrid = true)")], [Logarithmic axis, or grid lines.],
        [`SetMoreLogLabels(isMoreLogLabels = true)`], [Log axis: also label 2 to 9 times the powers of ten.],
        [`SetMoreLogLabelsIfFew(isMoreLogLabelsIfFew = true)`], [The same where the range holds fewer than three powers of ten (on x in the base plots).],
        [#names("SetColorScaleOffset(offset)", "SetColorScaleWidth(width)")], [Distance and width of the colour scale (Z; C of a 3d histogram).],
      ))
    ],
    [
      #api-section("Title, Label & Display", (
        [#names("SetTitleFont(font)", "SetLabelFont(font)", "SetTitleSize(size)", "SetLabelSize(size)")], [Title/label font and size.],
        [#names("SetTitleColor(color)", "SetLabelColor(color)", "SetTitleAlpha(alpha)", "SetLabelAlpha(alpha)")], [Title/label colour and transparency.],
        [#names("SetTitleOffset(offset)", "SetLabelOffset(offset)")], [Title/label offset from the axis.],
        [`SetLabelAngle(angle)`], [Tilt the bin labels of an x axis (degrees).],
        [#names("SetTitleCenter(center = true)", "SetLabelCenter(center = true)")], [Center the title or labels.],
        [#names("SetOppositeTicks(isOppositeTicks = true)", "SetNoExponent(isNoExponent = true)", "SetTickOrientation(mode)")], [Ticks on both sides, disable exponent notation, or set tick orientation (e.g. `"+-"`).],
        [`SetTimeFormat(fmt)`], [ROOT time-axis format string.],
        [`SetHideClippedLabels(hide = true)`], [Drop labels reaching beyond the pad (on in the base plots).],
        [`SetLabels(labels)`], [X, Y: ticks and labels at chosen values only, #if lang == "py" [`[(0, "0"), (3.14159, "#pi")]`] else [`{{0, "0"}, {3.14159, "#pi"}}`].],
      ))
    ],
  )
]

#slide[
  #slide-title("Appendix: Ratio")
  - Every `Data` accessor from the next two slides is also available on `Ratio`, except `Scatter(x, y, z)`. Styling and ranges always act on the ratio; data modifiers and data selection follow the active mode.
  #v(0.6em)
  #api-section("Ratio-specific", (
    [`SetCorrelated(correlated = true)`], [Treat numerator/denominator as correlated (e.g. one is a sub-sample of the other) -- applies binomial error propagation.],
    [`SetErrors(numer_errors)`], [Only the errors of the numerator (or `denom_errors`); `both_errors` is the default.],
    [`Numer()` / `Denom()` / `Both()`], [Following modifiers act on the numerator, the denominator, or both, before dividing. Data selection (`Project*`, `Define`, `Filter`, ...) follows the same mode.],
    [`Result()`], [Following modifiers act on the ratio itself (default). Data selection cannot act on the ratio: it is interpreted as `Numer()` with a warning.],
    [`AsRatio()`], [Called on data obtained via `pad(n)` / `GetData(n)`: access it as `Ratio`, e.g. `pad(2).AsRatio().SetCorrelated()`.],
  ))
]

#slide[
  #[]<appx-data>
  #slide-title("Appendix: Data (1/2) – Source, Range & Appearance")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Source, range & legend", (
        [`template(name, dataSource = {})`], [Use a `Data` object as template: a copy with the given name (and data source).],
        [`SetDataSource(dataset)`], [Set/override the data-source ID.],
        [`ApplyStyle(style)`], [Take over the look set in another `Data`, e.g. a template (options, text, legend entry, ranges, marker, line, fill, contours, `Npx`).],
        [#names("SetRangeX(min, max) / SetRangeY(min, max)", "SetMinRangeX(min) / SetMaxRangeX(max)", "SetMinRangeY(min) / SetMaxRangeY(max)")], [Restrict the range in which the data is drawn, fully or partially.],
        [`SetRangeX()` / `SetRangeY()`], [Remove a previously set range restriction.],
        [`SetLegendLabel(label)` / `SetLegend(legendID)`], [Set legend text, or assign to a specific legend.],
        [`SetLegendEntry(entry)`], [Appearance of the data's legend row, e.g. `LegendEntry().SetSymbolElements("F")`.],
        [#names("SetDrawOption(option) / SetDrawOption(alias)", "SetDrawOption()")], [Set a ROOT draw-option string or one of the #link(<appx-drawing-options>)[#text(fill: main-color)[predefined aliases]], or remove it.],
        [`SetTextFormat(fmt)`], [Number format of bin contents drawn with the `TEXT` option, e.g. `".0f"`.],
        [`SetTextAngle(angle)`], [Angle of those values, 0 to 90 degrees.],
        [`SetShiftX(shift)`], [Draw the points beside their x position, by a fraction of the bin width.],
      ), text-size: 11.5pt)
    ],
    [
      #api-section("Appearance & statistics box", (
        [`SetColor(color)` / `SetAlpha(alpha)`], [Set (or fade) marker, line and fill colour together.],
        [#names("SetMarker(style, size, color, alpha = 1)", "SetMarkerColor(color)", "SetMarkerStyle(style)", "SetMarkerSize(size)", "SetMarkerAlpha(alpha)")], [Marker appearance, all at once or individually.],
        [#names("SetLine(style, width, color, alpha = 1)", "SetLineColor(color)", "SetLineStyle(style)", "SetLineWidth(width)", "SetLineAlpha(alpha)")], [Line appearance, all at once or individually.],
        [#names("SetFill(style, color, alpha = 1)", "SetFillColor(color)", "SetFillStyle(style)", "SetFillAlpha(alpha)")], [Fill appearance, all at once or individually.],
        [`SetKeepInputStyle()`], [Keep the input's line, marker and fill.],
        [`SetDefinesFrame()`], [Use this object to define the plot frame.],
        [`SetContours(contours)` / `SetContours(nContours)`], [Set explicit contour levels or their count.],
        [`SetShowStats(format = "emr", title = {})`], [Statistics box of a histogram: ROOT's letters (`TStyle::SetOptStat`, e.g. `"eMR"`), the title as its first line.],
        [`SetStatsBox(statsBox)`], [Placement and appearance of the statistics box: a `StatsBox()` with the setters of `Box`.],
      ), text-size: 11.5pt)
    ],
  )
]

#slide[
  #slide-title("Appendix: Data (2/2) – Modifiers & Processing")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Transform existing data", (
        [`Normalize(min, max)` / `NormalizeArea(min, max)` / `NormalizeToMaximum(min, max)`], [Scale the sum of the bins, the area or the highest bin to one, optionally within an x range.],
        [`NormalizeColumns()` / `NormalizeRows()`], [Scale each column or row of a 2D histogram to a sum of one.],
        [`Scale(scaleFactor)`], [Scale the object's contents.],
        [`DivideBinWidth(divideBinWidth = true)`], [Divide contents by bin width.],
        [`Density()`], [Divide by bin width and scale the area to one: a probability density from counts.],
        [`Cumulative(forward = true)`], [Replace with the running sum. 1D histograms only.],
        [`RebinX(n)` / `RebinY(n)` / `RebinZ(n)`], [Rebin one axis: n bins merged, or to a list of new edges (edges of the input). Histograms only.],
        [`RebinXY(nx, ny)` / `RebinXYZ(nx, ny, nz)`], [Rebin two or three axes at once.],
        [`Smooth(nIterSmooth = 1)`], [Apply smoothing.],
        [`ScaleX(factor)` / `ScaleY(factor)` / `ScaleZ(factor)`], [Rescale an axis itself (e.g. a unit conversion).],
      ), text-size: 11.5pt)
      #v(0.6em)
      #api-section("Projections & profiles", (
        [`Project(dims, ranges = {}, unit = {})`], [N-dimensional projection; ranges in axis values or `bin_numbers`.],
        [`ProjectX(...)` / `ProjectY(...)`], [Standard projection of a 2D or 3D histogram.],
        [`Profile([averagedAxis,] dims, ranges = {}, unit = {})`], [Multi-dimensional profile.],
        [`ProfileX(...)` / `ProfileY(...)`], [Standard profile of a 2D histogram.],
      ), text-size: 11.5pt)
    ],
    [
      #api-section("Tree & table data", (
        [`Project1D(x, weight = {})` / `Project2D(x, y, weight = {})`], [1D/2D histogram from a column; `x` accepts a name, #if lang == "py" [`(name, nBins)`, `(name, nBins, (min, max))`, or `(name, edges)`] else [`{name, nBins}`, `{name, nBins, {min, max}}`, or `{name, edges}`].],
        [`Profile1D(x, profile, weight = {})` / `Profile2D(x, y, profile, weight = {})`], [1D/2D profile of one column over one or two others.],
        [`Efficiency1D(x, passed, weight = {})` / `Efficiency2D(x, y, passed, weight = {})`], [Fraction of the rows per bin for which `passed` holds, e.g. `"isReconstructed"`, with binomial errors (`TEfficiency`).],
        [`Scatter(x, y)`], [Points from two columns; expressions like `"sqrt(x*x+y*y)"` are valid.],
        [`Scatter(x, y, xErr, yErr)`], [Scatter plot with symmetric errors.],
        [`Scatter(x, y, xLo, xHi, yLo, yHi)`], [Scatter plot with asymmetric errors.],
        [`Scatter(x, y, z)`], [Points in 3D (2D graph), e.g. drawn as `points_colz` or `triangles`.],
        [`Define(key, value)`], [Define a derived variable for use in expressions.],
        [`Filter(filter)`], [Apply a row-selection expression, e.g. `"eta > 0"`. Chainable.],
        [`Join(tree, keys, alias)`], [Add the columns of another tree, e.g. `Join("scores")` row by row or #if lang == "py" [`Join(["events", "src"], ["run", "event"])`] else [`Join({"events", "src"}, {"run", "event"})`] by key (rows without a match are skipped, or kept with `keepUnmatched`); columns as `"scores.col"`. Chainable.],
        [`JoinByIndex(tree, indexColumn, alias)`], [Add the columns of the row an index column holds, counted within the joined tree of the same input, e.g. `JoinByIndex("O2collision", "fIndexCollisions")` for AO2D folders.],
        [`Entries(n)` / `Entries(min, max)`], [Limit processing to the first N entries or a range.],
      ), text-size: 11.5pt)
    ],
  )
]

#slide[
  #slide-title("Appendix: Text Boxes & Legends")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Box (shared by TextBox, LegendBox and StatsBox)", (
        [`SetPosition(x, y)` / `SetSize(w, h)`], [Position of the upper left corner, or dimensions of the box.],
        [`SetAutoPlacement(placement = best_corner)`], [Let SciRooPlot place the box: as close as possible to the corner of the frame where it fits best, or to a given one (`top_left`, `top_right`, `bottom_right`, `bottom_left`).],
        [#names("SetPadCoordinates()", "SetFrameCoordinates()", "SetUserCoordinates()")], [Position as fractions of the frame (default) or of the pad, or as axis values.],
        [#names("SetBorder(style, width, color, alpha = 1)", "SetBorderColor(color)", "SetBorderStyle(style)", "SetBorderWidth(width)", "SetBorderAlpha(alpha)")], [Border, all at once or individually.],
        [#names("SetText(font, size, color, alpha = 1)", "SetTextColor(color)", "SetTextFont(font)", "SetTextSize(size)", "SetTextAlpha(alpha)")], [Text styling, all at once or individually.],
        [#names("SetFill(style, color, alpha = 1)", "SetFillColor(color)", "SetFillStyle(style)", "SetFillAlpha(alpha)")], [Background fill, all at once or individually.],
        [`SetTransparent()` / `SetNoBox()`], [Transparent background, or remove border and fill.],
        [`SetMargin(m)` / `SetLineSpacing(s)`], [Internal margin, or spacing between lines/entries.],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
    ],
    [
      #api-section("TextBox", (
        [`SetText(text)`], [Set the displayed text (a list of lines, or one string with newlines).],
        [`SetTextAlign(align)`], [ROOT alignment code, e.g. `kHAlignCenter + kVAlignTop` (default `kHAlignLeft + kVAlignCenter`).],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
      #v(0.6em)
      #api-section("LegendBox", (
        [`SetTitle(title)` / `SetNumColumns(n)`], [Legend title, or number of columns.],
        [#names("AddEntry(label = \"\")", "AddDataEntry(padID, dataID)")], [Add a row of its own (no label: an empty line), see the next slide; or the row of data of another pad.],
        [`SetSymbolColScale(scale)`], [Scale the width of the symbol column.],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
      #v(0.6em)
      #api-section("LegendEntry: content and place", (
        [`SetLabel(label)` / `SetSymbolElements(elements)`], [Label text, or symbol elements of this entry (e.g. `"L"`, `"EP"`, `"F"`).],
        [`SetRefData(refDataID)`], [Take the style from data number `refDataID` of the pad.],
        [`AtTop()` / `BeforeData(n)` / `AfterData(n)`], [Place a row added with `AddEntry`.],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
      #if lang == "py" [
        #v(0.4em)
        #text(size: 12pt)[In Python, boxes are created via `pad.AddText()` and `pad.AddLegend()`.]
      ]
    ],
  )
]

#slide[
  #slide-title("Appendix: Legend Entries")
  - Legend entries take their marker, line and fill style from the data they belong to. Settings for all entries of a `LegendBox` override this, and settings of a single `LegendEntry` override both.
  - Rows added with `AddEntry` come after the rows of the data, or at the place given relative to the data of the pad (numbered as in `plot[1](n)`), whether or not that data has a row in this legend.
  #v(0.6em)
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("LegendBox: all entries", (
        [`SetDefaultSymbolElements(elements)`], [Symbol elements of entries without their own, e.g. `"L"`, `"EP"`, `"F"` (default: chosen from the data).],
        [`SetDefaultColor(color)` / `SetDefaultAlpha(alpha)`], [Marker, line and fill colour (or transparency) together.],
        [#names("SetDefaultMarkerColor(color)", "SetDefaultMarkerAlpha(alpha)", "SetDefaultMarkerStyle(style)", "SetDefaultMarkerSize(size)")], [Marker appearance.],
        [#names("SetDefaultLineColor(color)", "SetDefaultLineAlpha(alpha)", "SetDefaultLineStyle(style)", "SetDefaultLineWidth(width)")], [Line appearance.],
        [#names("SetDefaultFillColor(color)", "SetDefaultFillAlpha(alpha)", "SetDefaultFillStyle(style)")], [Fill appearance.],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
    ],
    [
      #api-section("LegendEntry: appearance", (
        [`SetColor(color)` / `SetAlpha(alpha)`], [Marker, line and fill colour (or transparency) together.],
        [#names("SetMarker(style, size, color)", "SetLine(style, width, color)", "SetFill(style, color)")], [Marker, line or fill at once (last argument alpha, default 1).],
        [#names("SetMarkerColor(color)", "SetMarkerAlpha(alpha)", "SetMarkerStyle(style)", "SetMarkerSize(size)")], [Marker appearance.],
        [#names("SetLineColor(color)", "SetLineAlpha(alpha)", "SetLineStyle(style)", "SetLineWidth(width)")], [Line appearance.],
        [#names("SetFillColor(color)", "SetFillAlpha(alpha)", "SetFillStyle(style)")], [Fill appearance.],
        [#names("SetTextColor(color)", "SetTextAlpha(alpha)", "SetTextFont(font)", "SetTextSize(size)")], [Label text appearance.],
      ), col-widths: (52%, 48%), text-size: 11.5pt)
    ],
  )
]

#slide[
  #slide-title("Appendix: Shapes, Images & Further Settings")
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-section("Shapes and images of a pad", (
        [#names("AddLine(pos1, pos2)", "AddArrow(pos1, pos2)")], [From one (x, y) point to another, in axis values; not cut at the frame.],
        [#names("AddVerticalLine(x)", "AddHorizontalLine(y)")], [Over the whole height, width of the frame.],
        [#names("AddRegion(pos1, pos2)", "AddRegionX(x1, x2)", "AddRegionY(y1, y2)")], [Rectangle between two corners, or a range over the whole height, width of the frame.],
        [#names("AddEllipse(center, radiusX, radiusY)", "AddPolygon(points)")], [Ellipse, or polygon (closed by itself).],
        [`AddImage(xPos, yPos, path)`], [Image file (`png`, `jpg`, ...); placed like a text.],
        [`GetShape(shapeID)` / `GetImage(imageID)`], [Retrieve one added before.],
        [`AcceptHint(id)`], [The hint with this id is meant: not given again for this pad.],
      ), text-size: 11.5pt)
      #v(0.6em)
      #api-section("Shape (also the line and fill setters)", (
        [#names("SetPadCoordinates()", "SetFrameCoordinates()", "SetUserCoordinates()")], [Positions as fractions of the pad or the frame, or as axis values (default).],
        [`SetBehindData()` / `SetOnTop()`], [Draw it behind the data, or over legends and texts.],
        [`SetArrowHead(style)` / `SetArrowSize(size)`], [Head of an arrow as in ROOT (default `"|>"`), its size as fraction of the longer canvas side.],
        [`SetArc(phiMin, phiMax)` / `SetRotation(theta)`], [Part and rotation of an ellipse, in degrees.],
      ), text-size: 11.5pt)
    ],
    [
      #api-section("Images, legends and inputs", (
        [`SetWidth(width)` / `SetHeight(height)`], [`ImageBox` (with the position setters of `Box`): size as fraction of the frame, one side follows from the other.],
        [`SetColumnSpacing(spacing)`], [`LegendBox`: space between the columns, in units of the text height.],
        [`SetOrderTopDown(topDown = true)`], [`LegendBox`: fill the first column before the next one.],
        [`data.GetLegendEntry()`], [The row of a `Data` object, to style it.],
        [`AddSymbolOf(dataID)`], [`LegendEntry`: draw the symbol of other data too, e.g. a line on its band.],
        [`ExpandInputs(dataSource)`], [`PlotManager`: the inputs of a data source, wildcards and folders resolved.],
      ), text-size: 11.5pt)
      #v(0.6em)
      #api-section("Base plots and panels", (
        [`BasePlotShape().SetAspectRatio(ratio)`], [Shape of `_wide` and `_tall` panels (1.618); the last argument of `MakeBasePlot(name, sizes, shape)`.],
        [`BasePlotShape().SetRatioHeight(height)`], [Height of the ratio panels (0.37).],
        [`Panel().Span(columns, rows = 1)`], [A cell over several columns or rows.],
        [`SpacingAbove(px)` / `SpacingLeft(px)`], [`Panel`: space to the touching cells above, on the left.],
        [#names("SetColorScaleOffset(px)", "SetColorScaleWidth(px)")], [`PanelLayout`: distance of the colour scale from the frame (5.12), its width (46.08).],
        [`SetCommonTitles(common = true)`], [`PanelLayout`: one title for touching panels showing the same one.],
      ), text-size: 11.5pt)
    ],
  )
]

#slide[
  #[]<appx-drawing-options>
  #slide-title("Appendix: Drawing Options – Histograms & Graphs")
  - Pass any alias below to `SetDrawOption()` instead of a raw ROOT draw-option string -- the table shows the actual ROOT string it expands to for each data kind. Without an option: `hist` with a fill (graphs: `area`), `points` with a marker set, errors or from `Scatter`, else `hist` (graphs: `line`); 2D: `colz`.
  - The base word names the appearance, suffixes add one feature: `_xerr` also draws the x errors, `_endcaps` draws end caps, `_text` writes the values, `_arrows` ends the error bars with arrows (limits), `_smooth` smooths, `_nomarkers` omits the markers, `_clipped` cuts the line at the frame instead of drawing it along the frame edge. Every alias works for both kinds: where ROOT has no option for one of them, the data is converted and drawn as the other.
  #v(0.4em)
  #block(
    fill: rgb("fafafa"),
    stroke: 1pt + rgb("d0d7de"),
    radius: 10pt,
    inset: 12pt,
    width: 100%,
  )[
    #set text(size: 11.5pt)
    #table(
      columns: (13%, 18.5%, 18.5%, 13%, 18.5%, 18.5%),
      stroke: none,
      inset: (x: 0.5em, y: 0.28em),
      align: left + horizon,
      fill: (x, y) => if calc.rem(y, 2) == 0 { tint } else { white },
      [*Alias*], [*Histograms*], [*Graphs*], [*Alias*], [*Histograms*], [*Graphs*],
      [`points`], [`X0 E P`], [`P Z` #text(size: 9.5pt, fill: gray)[(x errors removed)]], [`area`], [`HIST LF2`], [`X L` #text(size: 9.5pt, fill: gray)[(polygon to zero)]],
      [`points_xerr`], [`E P`], [`P Z`], [`area_smooth`], [`HIST CF`], [as histogram],
      [`points_endcaps`], [`X0 E1 P`], [`P` #text(size: 9.5pt, fill: gray)[(x errors removed)]], [`band`], [as graph], [`3`],
      [`points_xerr_endcaps`], [`E1 P`], [`P`], [`band_smooth`], [as graph], [`3` #text(size: 9.5pt, fill: gray)[(smoothed)]],
      [`points_line`], [as graph], [`P Z L` #text(size: 9.5pt, fill: gray)[(x errors removed)]], [`boxes`], [`E2`], [`P2`],
      [`points_text`], [`X0 E P` #text(size: 9.5pt, fill: gray)[(+ values)]], [`P Z` #text(size: 9.5pt, fill: gray)[(+ values)]], [`boxes_nomarkers`], [`E2` #text(size: 9.5pt, fill: gray)[(markers removed)]], [`2`],
      [`points_arrows`], [as graph], [`P Z |>` #text(size: 9.5pt, fill: gray)[(x errors removed)]], [`brackets`], [as graph], [`[]`],
      [`line`], [`HIST L` #text(size: 9.5pt, fill: gray)[(no fill)]], [`X L`], [`text`], [`HIST TEXT`], [as histogram],
      [`curve`], [`HIST C` #text(size: 9.5pt, fill: gray)[(no fill)]], [`X C`], [`curve_clipped`], [as graph #text(size: 9.5pt, fill: gray)[(cut at frame)]], [`X C`],
      [`hist`], [`HIST`], [as histogram], [`hist_clipped`], [as graph #text(size: 9.5pt, fill: gray)[(cut at frame)]], [as histogram],
      [`hist_open`], [`HIST ][`], [as histogram], [`hist_open_clipped`], [as graph #text(size: 9.5pt, fill: gray)[(cut at frame)]], [as histogram],
      [`bars`], [as graph], [`X B`], [], [], [],
      [`hbars`], [`HIST HBAR`], [as histogram], [], [], [],
    )
  ]
]

#slide[
  #slide-title("Appendix: Drawing Options – 2D Histograms")
  - These aliases apply to 2D data (`TH2`-like histograms): colour maps, surfaces, contours, legos, and candle plots.
  - The base word is the plain style, `_col` colours the lines by the contents, `_fill` fills by the contents, a trailing `z` also draws the colour axis.
  #v(0.4em)
  #grid(
    columns: (49%, 49%),
    gutter: 2%,
    [
      #api-table((
        [`col` / `colz`], [`COL` / `COLZ`],
        [`col_clamped` / `colz_clamped`], [`COL0` / `COLZ0`],
        [`colz_text`], [`COLZ TEXT`],
        [`box`], [`BOX`],
        [`text`], [`TEXT`],
        [`lego`], [`LEGO1 0`],
        [`lego_col` / `lego_colz`], [`LEGO2 0` / `LEGO2Z 0`],
        [`lego_noborders`], [`LEGO3 0`],
        [`surf`], [`SURF`],
        [`surf_col` / `surf_colz`], [`SURF1` / `SURF1Z`],
        [`surf_fill` / `surf_fillz`], [`SURF2` / `SURF2Z`],
        [`surf_contours`], [`SURF3`],
        [`surf_shaded`], [`SURF4`],
      ), col-widths: (44%, 56%), text-size: 13pt)
    ],
    [
      #api-table((
        [`cont`], [`CONT3`],
        [`cont_col` / `cont_colz`], [`CONT1` / `CONT1Z`],
        [`cont_fill` / `cont_fillz`], [`CONT0` / `CONTZ`],
        [`cont_smooth` / `cont_smoothz`], [`CONT4` / `CONT4Z`],
        [`candle`], [`CANDLEX2` #text(size: 10pt, fill: gray)[(whiskers 1.5 IQR, outliers)]],
        [`candle_minmax`], [`CANDLEX1` #text(size: 10pt, fill: gray)[(whiskers to extremes, mean)]],
        [`candle_mean` / `candle_notched`], [`CANDLEX3` / `CANDLEX4`],
        [`candle_points` / `candle_scatter`], [`CANDLEX5` / `CANDLEX6`],
        [`candle_meanline`], [`CANDLEX(111101)` #text(size: 10pt, fill: gray)[(mean line instead of median)]],
        [`violin` / `violin_minmax`], [`VIOLINX2` / `VIOLINX1`],
      ), col-widths: (44%, 56%), text-size: 13pt)
    ],
  )
]

#slide[
  #slide-title("Appendix: Drawing Options – Functions & 2D Graphs")
  - Functions (`TF1`) are drawn from their values at `SetNpx` points: `points` (`P`), `line` (`L`), `curve` (`C`), `area` (`L`), `area_smooth` (`C`). With a fill set, the area between the curve and zero is filled (`line` and `curve` drop the fill).
  - 2D graphs and 2D functions take the colour map, lego, surface and contour aliases of 2D histograms (drawn from an interpolated grid, so no `box`, `text`, candles or violins).
  - Only 2D graphs have their points and Delaunay triangles, drawn in 3D: as the first data of a pad they get an empty lego frame, later data needs such a 3D frame. `AXIS` keeps ROOT from painting the empty grid of the points.
  - 3D histograms: `box` (`BOX`), `col` / `colz` (`BOX2` / `BOX2Z`, the default), `iso` (`ISO`). 3D functions (`TF3`): `iso`, the surface f = 0.
  #v(0.4em)
  #api-table((
    [`triangles` / `triangles_wire`], [`TRI` #text(size: 10pt, fill: gray)[(filled with the fill colour)] / `TRIW`],
    [`triangles_col` / `triangles_colz`], [`TRI1` / `TRI1Z` #text(size: 10pt, fill: gray)[(coloured by z, with edges)]],
    [`triangles_fill` / `triangles_fillz`], [`TRI2` / `TRI2Z` #text(size: 10pt, fill: gray)[(coloured by z)]],
    [`points`], [`P AXIS` #text(size: 10pt, fill: gray)[(+ `ERR` for graphs with errors)]],
    [`points_col` / `points_colz`], [`PCOL AXIS` / `PCOLZ AXIS` #text(size: 10pt, fill: gray)[(coloured by z)]],
    [`line`], [`LINE AXIS` #text(size: 10pt, fill: gray)[(polyline through the points)]],
  ), col-widths: (40%, 60%), text-size: 13pt)
]

#slide[
  #slide-title("Appendix: Drawing Options – Polar Coordinates")
  - 2D histograms, graphs and functions: x is the angle (its range is one full turn, oriented as by ROOT's `POL`), y the radius.
  - The colour maps fill a disc in a square frame, measured by a radial axis below it instead of the cartesian axes; their cells have no outline unless the data sets a line width.
  #v(0.4em)
  #api-table((
    [`col_polar` / `colz_polar`], [`COL POL` / `COLZ POL`],
    [`lego_polar` / `lego_col_polar`], [`LEGO1 0 POL` / `LEGO2 0 POL`],
    [`surf_polar` / `surf_col_polar`], [`SURF POL` / `SURF1 POL`],
  ), col-widths: (40%, 60%), text-size: 13pt)
  #v(0.4em)
  - Polar graphs (`TGraphPolar`: angle in radians, radius) are drawn on a polar grid that fills the pad, so a square base plot such as `1d` keeps it round. The settings of the x and y axes (ranges, divisions, label font, size and colour) apply to angle and radius; the points aliases also draw the error bars.
]

"""
    SciRooPlot - ROOT-based C++ and Python framework to define, organize and generate plots

    This module provides Python bindings for the SciRooPlot C++ library, allowing
    users to programmatically define and generate publication-ready plots from Python.

    Example usage:
        from SciRooPlot import *

        pm = PlotManager()
        pm.AddDataSource("dataSource", "/path/to/file.root")

        plot = Plot("name", "group")
        plot[1].AddData("histo", "dataSource", "my label")

        pm.AddPlot(plot)
        pm.SetOutputDirectory("/path/to/output")
        pm.GeneratePlots(mode="pdf")

"""
from __future__ import annotations
import typing
from . import logger
__all__: list[str] = ['Axis', 'BasePlotShape', 'ColorScale', 'Data', 'Empty', 'Function', 'Gap', 'Hole', 'ImageBox', 'LegendBox', 'LegendEntry', 'Pad', 'Panel', 'PanelLayout', 'Plot', 'PlotManager', 'Ratio', 'Shape', 'StatsBox', 'TextBox', 'area', 'area_smooth', 'band', 'band_smooth', 'bars', 'best_corner', 'bin_numbers', 'both_errors', 'bottom_left', 'bottom_right', 'box', 'box_placement_t', 'boxes', 'boxes_nomarkers', 'brackets', 'candle', 'candle_mean', 'candle_meanline', 'candle_minmax', 'candle_notched', 'candle_points', 'candle_scatter', 'col', 'col_clamped', 'col_polar', 'colz', 'colz_clamped', 'colz_polar', 'colz_text', 'cont', 'cont_col', 'cont_colz', 'cont_fill', 'cont_fillz', 'cont_smooth', 'cont_smoothz', 'coordinates_t', 'curve', 'curve_clipped', 'denom_errors', 'draw_option_t', 'frame_coordinates', 'graph', 'hbars', 'hist', 'hist_clipped', 'hist_open', 'hist_open_clipped', 'histo', 'histo2d', 'iso', 'kAlpine', 'kAquamarine', 'kArmy', 'kAsh', 'kAtlantic', 'kAurora', 'kAvocado', 'kAzure', 'kBeach', 'kBird', 'kBlack', 'kBlackBody', 'kBlue', 'kBlueGreenYellow', 'kBlueRedYellow', 'kBlueYellow', 'kBrown', 'kBrownCyan', 'kCMYK', 'kCandy', 'kCherry', 'kCircle', 'kCividis', 'kCoffee', 'kColorPrintableOnGrey', 'kCool', 'kCopper', 'kCubehelix', 'kCyan', 'kDarkBodyRadiator', 'kDarkRainBow', 'kDarkRainbow', 'kDarkTerrain', 'kDashDotted', 'kDashed', 'kDeepSea', 'kDot', 'kDotted', 'kFAlhambra', 'kFBricks', 'kFCircles', 'kFDashed1', 'kFDashed2', 'kFDiamonds', 'kFDotted1', 'kFDotted2', 'kFDotted3', 'kFEmpty', 'kFFrieze', 'kFHatched1', 'kFHatched3', 'kFHatched4', 'kFMetopes', 'kFMondrian', 'kFPyramids', 'kFScales', 'kFSnowflakes', 'kFSolid', 'kFStars1', 'kFStars2', 'kFTiles', 'kFWaves1', 'kFWaves2', 'kFWicker', 'kFall', 'kFourSquaresPlus', 'kFourSquaresX', 'kFruitPunch', 'kFuchsia', 'kFullCircle', 'kFullCross', 'kFullCrossX', 'kFullDiamond', 'kFullDotLarge', 'kFullDotMedium', 'kFullDotSmall', 'kFullDoubleDiamond', 'kFullFourTrianglesPlus', 'kFullFourTrianglesX', 'kFullSquare', 'kFullStar', 'kFullThreeTriangles', 'kFullTriangleDown', 'kFullTriangleUp', 'kGistEarth', 'kGrape', 'kGray', 'kGreen', 'kGreenBrownTerrain', 'kGreenPink', 'kGreenRedViolet', 'kGreyScale', 'kGreyYellow', 'kHAlignCenter', 'kHAlignLeft', 'kHAlignRight', 'kHatched2', 'kInvertedDarkBodyRadiator', 'kIsland', 'kLake', 'kLightTemperature', 'kLightTerrain', 'kMagenta', 'kMint', 'kMultiply', 'kNeon', 'kOcean', 'kOctagonCross', 'kOpenCircle', 'kOpenCross', 'kOpenCrossX', 'kOpenDiamond', 'kOpenDiamondCross', 'kOpenDoubleDiamond', 'kOpenFourTrianglesPlus', 'kOpenFourTrianglesX', 'kOpenSquare', 'kOpenSquareDiagonal', 'kOpenStar', 'kOpenThreeTriangles', 'kOpenTriangleDown', 'kOpenTriangleUp', 'kOrange', 'kP10Ash', 'kP10Blue', 'kP10Brown', 'kP10Cyan', 'kP10Gray', 'kP10Green', 'kP10Orange', 'kP10Red', 'kP10Violet', 'kP10Yellow', 'kP6Blue', 'kP6Grape', 'kP6Gray', 'kP6Red', 'kP6Violet', 'kP6Yellow', 'kP8Azure', 'kP8Blue', 'kP8Cyan', 'kP8Gray', 'kP8Green', 'kP8Orange', 'kP8Pink', 'kP8Red', 'kPastel', 'kPearl', 'kPigeon', 'kPink', 'kPlum', 'kPlus', 'kRainBow', 'kRainbow', 'kRed', 'kRedBlue', 'kRose', 'kRust', 'kSandyTerrain', 'kSienna', 'kSolar', 'kSolid', 'kSouthWest', 'kSpring', 'kStar', 'kStarryNight', 'kSunset', 'kTeal', 'kTemperatureMap', 'kThermometer', 'kUserFunctions', 'kUserGraphs', 'kVAlignBottom', 'kVAlignCenter', 'kVAlignTop', 'kValentine', 'kViolet', 'kViridis', 'kVisibleSpectrum', 'kWaterMelon', 'kWhite', 'kYellow', 'lego', 'lego_col', 'lego_col_polar', 'lego_colz', 'lego_noborders', 'lego_polar', 'line', 'logger', 'numer_errors', 'pad_coordinates', 'points', 'points_arrows', 'points_col', 'points_colz', 'points_endcaps', 'points_line', 'points_text', 'points_xerr', 'points_xerr_endcaps', 'range_unit_t', 'ratio_errors_t', 'surf', 'surf_col', 'surf_col_polar', 'surf_colz', 'surf_contours', 'surf_fill', 'surf_fillz', 'surf_polar', 'surf_shaded', 'table', 'text', 'top_left', 'top_right', 'triangles', 'triangles_col', 'triangles_colz', 'triangles_fill', 'triangles_fillz', 'triangles_wire', 'user_coordinates', 'violin', 'violin_minmax']
class draw_option_t:
    """
    Members:

      points

      points_xerr

      points_endcaps

      points_xerr_endcaps

      points_line

      points_text

      points_arrows

      points_col

      points_colz

      line

      curve

      curve_clipped

      hist

      hist_open

      hist_clipped

      hist_open_clipped

      bars

      hbars

      area

      area_smooth

      band

      band_smooth

      boxes

      boxes_nomarkers

      brackets

      text

      col

      colz

      colz_text

      col_clamped

      colz_clamped

      box

      iso

      lego

      lego_col

      lego_colz

      lego_noborders

      surf

      surf_col

      surf_colz

      surf_fill

      surf_fillz

      surf_contours

      surf_shaded

      col_polar

      colz_polar

      lego_polar

      lego_col_polar

      surf_polar

      surf_col_polar

      triangles

      triangles_wire

      triangles_col

      triangles_colz

      triangles_fill

      triangles_fillz

      cont

      cont_col

      cont_colz

      cont_fill

      cont_fillz

      cont_smooth

      cont_smoothz

      candle

      candle_minmax

      candle_mean

      candle_notched

      candle_points

      candle_scatter

      candle_meanline

      violin

      violin_minmax
    """
    __members__: typing.ClassVar[dict[str, draw_option_t]]
    area: typing.ClassVar[draw_option_t]
    area_smooth: typing.ClassVar[draw_option_t]
    band: typing.ClassVar[draw_option_t]
    band_smooth: typing.ClassVar[draw_option_t]
    bars: typing.ClassVar[draw_option_t]
    box: typing.ClassVar[draw_option_t]
    boxes: typing.ClassVar[draw_option_t]
    boxes_nomarkers: typing.ClassVar[draw_option_t]
    brackets: typing.ClassVar[draw_option_t]
    candle: typing.ClassVar[draw_option_t]
    candle_mean: typing.ClassVar[draw_option_t]
    candle_meanline: typing.ClassVar[draw_option_t]
    candle_minmax: typing.ClassVar[draw_option_t]
    candle_notched: typing.ClassVar[draw_option_t]
    candle_points: typing.ClassVar[draw_option_t]
    candle_scatter: typing.ClassVar[draw_option_t]
    col: typing.ClassVar[draw_option_t]
    col_clamped: typing.ClassVar[draw_option_t]
    col_polar: typing.ClassVar[draw_option_t]
    colz: typing.ClassVar[draw_option_t]
    colz_clamped: typing.ClassVar[draw_option_t]
    colz_polar: typing.ClassVar[draw_option_t]
    colz_text: typing.ClassVar[draw_option_t]
    cont: typing.ClassVar[draw_option_t]
    cont_col: typing.ClassVar[draw_option_t]
    cont_colz: typing.ClassVar[draw_option_t]
    cont_fill: typing.ClassVar[draw_option_t]
    cont_fillz: typing.ClassVar[draw_option_t]
    cont_smooth: typing.ClassVar[draw_option_t]
    cont_smoothz: typing.ClassVar[draw_option_t]
    curve: typing.ClassVar[draw_option_t]
    curve_clipped: typing.ClassVar[draw_option_t]
    hbars: typing.ClassVar[draw_option_t]
    hist: typing.ClassVar[draw_option_t]
    hist_clipped: typing.ClassVar[draw_option_t]
    hist_open: typing.ClassVar[draw_option_t]
    hist_open_clipped: typing.ClassVar[draw_option_t]
    iso: typing.ClassVar[draw_option_t]
    lego: typing.ClassVar[draw_option_t]
    lego_col: typing.ClassVar[draw_option_t]
    lego_col_polar: typing.ClassVar[draw_option_t]
    lego_colz: typing.ClassVar[draw_option_t]
    lego_noborders: typing.ClassVar[draw_option_t]
    lego_polar: typing.ClassVar[draw_option_t]
    line: typing.ClassVar[draw_option_t]
    points: typing.ClassVar[draw_option_t]
    points_arrows: typing.ClassVar[draw_option_t]
    points_col: typing.ClassVar[draw_option_t]
    points_colz: typing.ClassVar[draw_option_t]
    points_endcaps: typing.ClassVar[draw_option_t]
    points_line: typing.ClassVar[draw_option_t]
    points_text: typing.ClassVar[draw_option_t]
    points_xerr: typing.ClassVar[draw_option_t]
    points_xerr_endcaps: typing.ClassVar[draw_option_t]
    surf: typing.ClassVar[draw_option_t]
    surf_col: typing.ClassVar[draw_option_t]
    surf_col_polar: typing.ClassVar[draw_option_t]
    surf_colz: typing.ClassVar[draw_option_t]
    surf_contours: typing.ClassVar[draw_option_t]
    surf_fill: typing.ClassVar[draw_option_t]
    surf_fillz: typing.ClassVar[draw_option_t]
    surf_polar: typing.ClassVar[draw_option_t]
    surf_shaded: typing.ClassVar[draw_option_t]
    text: typing.ClassVar[draw_option_t]
    triangles: typing.ClassVar[draw_option_t]
    triangles_col: typing.ClassVar[draw_option_t]
    triangles_colz: typing.ClassVar[draw_option_t]
    triangles_fill: typing.ClassVar[draw_option_t]
    triangles_fillz: typing.ClassVar[draw_option_t]
    triangles_wire: typing.ClassVar[draw_option_t]
    violin: typing.ClassVar[draw_option_t]
    violin_minmax: typing.ClassVar[draw_option_t]
    def __eq__(self, other: typing.Any) -> bool:
        ...
    def __getstate__(self) -> int:
        ...
    def __hash__(self) -> int:
        ...
    def __init__(self, value: int) -> None:
        ...
    def __repr__(self) -> str:
        ...
    def __setstate__(self, state: int) -> None:
        ...
    def __str__(self) -> str:
        ...
    @property
    def name(self) -> str:
        ...
    @property
    def value(self) -> int:
        ...
class box_placement_t:
    """
    Members:

      best_corner

      top_left

      top_right

      bottom_right

      bottom_left
    """
    __members__: typing.ClassVar[dict[str, box_placement_t]]
    best_corner: typing.ClassVar[box_placement_t]
    bottom_left: typing.ClassVar[box_placement_t]
    bottom_right: typing.ClassVar[box_placement_t]
    top_left: typing.ClassVar[box_placement_t]
    top_right: typing.ClassVar[box_placement_t]
    def __eq__(self, other: typing.Any) -> bool:
        ...
    def __getstate__(self) -> int:
        ...
    def __hash__(self) -> int:
        ...
    def __init__(self, value: int) -> None:
        ...
    def __repr__(self) -> str:
        ...
    def __setstate__(self, state: int) -> None:
        ...
    def __str__(self) -> str:
        ...
    @property
    def name(self) -> str:
        ...
    @property
    def value(self) -> int:
        ...
class coordinates_t:
    """
    Members:

      pad_coordinates

      frame_coordinates

      user_coordinates
    """
    __members__: typing.ClassVar[dict[str, coordinates_t]]
    frame_coordinates: typing.ClassVar[coordinates_t]
    pad_coordinates: typing.ClassVar[coordinates_t]
    user_coordinates: typing.ClassVar[coordinates_t]
    def __eq__(self, other: typing.Any) -> bool:
        ...
    def __getstate__(self) -> int:
        ...
    def __hash__(self) -> int:
        ...
    def __init__(self, value: int) -> None:
        ...
    def __repr__(self) -> str:
        ...
    def __setstate__(self, state: int) -> None:
        ...
    def __str__(self) -> str:
        ...
    @property
    def name(self) -> str:
        ...
    @property
    def value(self) -> int:
        ...
class range_unit_t:
    """
    Members:

      bin_numbers
    """
    __members__: typing.ClassVar[dict[str, range_unit_t]]
    bin_numbers: typing.ClassVar[range_unit_t]
    def __eq__(self, other: typing.Any) -> bool:
        ...
    def __getstate__(self) -> int:
        ...
    def __hash__(self) -> int:
        ...
    def __init__(self, value: int) -> None:
        ...
    def __repr__(self) -> str:
        ...
    def __setstate__(self, state: int) -> None:
        ...
    def __str__(self) -> str:
        ...
    @property
    def name(self) -> str:
        ...
    @property
    def value(self) -> int:
        ...
class ratio_errors_t:
    """
    Members:

      both_errors

      numer_errors

      denom_errors
    """
    __members__: typing.ClassVar[dict[str, ratio_errors_t]]
    both_errors: typing.ClassVar[ratio_errors_t]
    denom_errors: typing.ClassVar[ratio_errors_t]
    numer_errors: typing.ClassVar[ratio_errors_t]
    def __eq__(self, other: typing.Any) -> bool:
        ...
    def __getstate__(self) -> int:
        ...
    def __hash__(self) -> int:
        ...
    def __init__(self, value: int) -> None:
        ...
    def __repr__(self) -> str:
        ...
    def __setstate__(self, state: int) -> None:
        ...
    def __str__(self) -> str:
        ...
    @property
    def name(self) -> str:
        ...
    @property
    def value(self) -> int:
        ...
class LegendEntry:
    """
    A row of a legend: the row of a data item (styled with Data::GetLegendEntry or SetLegendEntry) or a row added with LegendBox::AddEntry.
    """
    @typing.overload
    def AddSymbolOf(self, dataID: int) -> LegendEntry:
        """
        the symbol also shows that of other data, e.g. a line over its band
        """
    @typing.overload
    def AddSymbolOf(self, dataIDs: typing.Sequence[int]) -> LegendEntry:
        """
        the symbol also shows those of several other data
        """
    def AfterData(self, dataID: int) -> LegendEntry:
        """
        row after that of the data with this number, e.g. a model drawn under the data but listed after it
        """
    def AtTop(self) -> LegendEntry:
        """
        row before all others
        """
    def BeforeData(self, dataID: int) -> LegendEntry:
        """
        row before that of the data with this number
        """
    def Print(self) -> None:
        ...
    def SetAlpha(self, alpha: float) -> LegendEntry:
        """
        marker, line and fill, 0 (transparent) to 1 (opaque)
        """
    def SetColor(self, color: int | str | tuple[float, float, float]) -> LegendEntry:
        """
        marker, line and fill
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendEntry:
        ...
    def SetFillAlpha(self, alpha: float) -> LegendEntry:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> LegendEntry:
        ...
    def SetFillStyle(self, style: int) -> LegendEntry:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetLabel(self, label: str) -> LegendEntry:
        """
        text of the row; for the row of a data item use Data::SetLegendLabel
        """
    def SetLine(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendEntry:
        ...
    def SetLineAlpha(self, alpha: float) -> LegendEntry:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetLineColor(self, color: int | str | tuple[float, float, float]) -> LegendEntry:
        ...
    def SetLineStyle(self, style: int) -> LegendEntry:
        """
        ROOT's line style, e.g. kSolid, kDashed, kDotted
        """
    def SetLineWidth(self, width: float) -> LegendEntry:
        """
        pixels, whole numbers (base plots: 5)
        """
    def SetMarker(self, style: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendEntry:
        ...
    def SetMarkerAlpha(self, alpha: float) -> LegendEntry:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetMarkerColor(self, color: int | str | tuple[float, float, float]) -> LegendEntry:
        ...
    def SetMarkerSize(self, size: float) -> LegendEntry:
        """
        1 is 8 pixels (base plots: 1.4)
        """
    def SetMarkerStyle(self, style: int) -> LegendEntry:
        """
        ROOT's marker number, e.g. kFullCircle
        """
    def SetRefData(self, refDataID: int) -> LegendEntry:
        """
        number of the data whose symbol and values the row shows
        """
    def SetSymbolElements(self, symbolElements: str) -> LegendEntry:
        """
        letters: L line, P marker, F fill, E error bar (default: as the data is drawn)
        """
    def SetText(self, font: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendEntry:
        ...
    def SetTextAlpha(self, alpha: float) -> LegendEntry:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetTextColor(self, color: int | str | tuple[float, float, float]) -> LegendEntry:
        ...
    def SetTextFont(self, font: int) -> LegendEntry:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetTextSize(self, size: float) -> LegendEntry:
        """
        fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
        """
    def __copy__(self) -> LegendEntry:
        ...
    def __deepcopy__(self, memo: dict) -> LegendEntry:
        ...
    def __init__(self) -> None:
        ...
class LegendBox:
    """
    A legend of a pad: a row for each data with a label, and rows added to it.
    """
    def AddDataEntry(self, padID: int, dataID: int) -> LegendEntry:
        """
        row for data drawn in another pad, with its symbol, look and label
        """
    def AddEntry(self, label: str = '') -> LegendEntry:
        """
        row of its own; without label: an empty line
        """
    def Print(self) -> None:
        ...
    def SetAutoPlacement(self, placement: box_placement_t = box_placement_t.best_corner) -> LegendBox:
        """
        placed where it covers no data, close to the best or the given corner of the frame
        """
    def SetBorder(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendBox:
        ...
    def SetBorderAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetBorderColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetBorderStyle(self, style: int) -> LegendBox:
        """
        as SetLineStyle
        """
    def SetBorderWidth(self, width: float) -> LegendBox:
        """
        pixels, whole numbers; 0: no border
        """
    def SetColumnSpacing(self, spacing: float) -> LegendBox:
        """
        space between columns, in text heights (default: 1)
        """
    def SetDefaultAlpha(self, alpha: float) -> LegendBox:
        """
        marker, line and fill of the symbols, 0 (transparent) to 1 (opaque)
        """
    def SetDefaultColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        """
        marker, line and fill of the symbols
        """
    def SetDefaultFillAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetDefaultFillColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetDefaultFillStyle(self, style: int) -> LegendBox:
        """
        as SetFillStyle
        """
    def SetDefaultLineAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetDefaultLineColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetDefaultLineStyle(self, style: int) -> LegendBox:
        """
        as SetLineStyle
        """
    def SetDefaultLineWidth(self, width: float) -> LegendBox:
        """
        pixels, whole numbers
        """
    def SetDefaultMarkerAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetDefaultMarkerColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetDefaultMarkerSize(self, size: float) -> LegendBox:
        """
        1 is 8 pixels
        """
    def SetDefaultMarkerStyle(self, style: int) -> LegendBox:
        """
        as SetMarkerStyle
        """
    def SetDefaultSymbolElements(self, symbolElements: str) -> LegendBox:
        """
        for rows that set none, letters: L line, P marker, F fill, E error bar (default: as the data is drawn)
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendBox:
        ...
    def SetFillAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetFillStyle(self, style: int) -> LegendBox:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetFrameCoordinates(self) -> LegendBox:
        """
        position and size as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner (default)
        """
    def SetLineSpacing(self, lineSpacing: float) -> LegendBox:
        """
        space between lines, in text heights (default: 0.3)
        """
    def SetMargin(self, margin: float) -> LegendBox:
        """
        space between border and text, fraction of the pad (legends and texts: 0.01)
        """
    def SetNoBox(self) -> LegendBox:
        """
        no background fill and no border
        """
    def SetNumColumns(self, numColumns: int) -> LegendBox:
        """
        default: 1
        """
    def SetOrderTopDown(self, topDown: bool = True) -> LegendBox:
        """
        fills the first column before the next one (default: row by row)
        """
    def SetPadCoordinates(self) -> LegendBox:
        """
        position and size as fractions of the pad
        """
    def SetPosition(self, x: float, y: float) -> LegendBox:
        """
        upper left corner, fractions of the frame unless other coordinates are set
        """
    def SetSize(self, width: float, height: float) -> LegendBox:
        """
        width and height, fractions of the frame, with other coordinates of the pad (default: fits the text)
        """
    def SetSymbolColScale(self, scale: float) -> LegendBox:
        """
        factor for the width of the symbols (default: 1)
        """
    def SetText(self, font: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> LegendBox:
        ...
    def SetTextAlpha(self, alpha: float) -> LegendBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetTextColor(self, color: int | str | tuple[float, float, float]) -> LegendBox:
        ...
    def SetTextFont(self, font: int) -> LegendBox:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetTextSize(self, size: float) -> LegendBox:
        """
        fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
        """
    def SetTitle(self, title: str) -> LegendBox:
        ...
    def SetTransparent(self) -> LegendBox:
        """
        no background fill
        """
    def SetUserCoordinates(self) -> LegendBox:
        """
        position as axis values, size as fractions of the pad
        """
    def __copy__(self) -> LegendBox:
        ...
    def __deepcopy__(self, memo: dict) -> LegendBox:
        ...
class TextBox:
    """
    A text in a pad, of one or more lines.
    """
    def Print(self) -> None:
        ...
    def SetAutoPlacement(self, placement: box_placement_t = box_placement_t.best_corner) -> TextBox:
        """
        placed where it covers no data, close to the best or the given corner of the frame
        """
    def SetBorder(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> TextBox:
        ...
    def SetBorderAlpha(self, alpha: float) -> TextBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetBorderColor(self, color: int | str | tuple[float, float, float]) -> TextBox:
        ...
    def SetBorderStyle(self, style: int) -> TextBox:
        """
        as SetLineStyle
        """
    def SetBorderWidth(self, width: float) -> TextBox:
        """
        pixels, whole numbers; 0: no border
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> TextBox:
        ...
    def SetFillAlpha(self, alpha: float) -> TextBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> TextBox:
        ...
    def SetFillStyle(self, style: int) -> TextBox:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetFrameCoordinates(self) -> TextBox:
        """
        position and size as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner (default)
        """
    def SetLineSpacing(self, lineSpacing: float) -> TextBox:
        """
        space between lines, in text heights (default: 0.3)
        """
    def SetMargin(self, margin: float) -> TextBox:
        """
        space between border and text, fraction of the pad (legends and texts: 0.01)
        """
    def SetNoBox(self) -> TextBox:
        """
        no background fill and no border
        """
    def SetPadCoordinates(self) -> TextBox:
        """
        position and size as fractions of the pad
        """
    def SetPosition(self, x: float, y: float) -> TextBox:
        """
        upper left corner, fractions of the frame unless other coordinates are set
        """
    def SetSize(self, width: float, height: float) -> TextBox:
        """
        width and height, fractions of the frame, with other coordinates of the pad (default: fits the text)
        """
    @typing.overload
    def SetText(self, text: str) -> TextBox:
        """
        lines separated by "\\n", may hold values of the data: "<mean:1[.2f]>" of data 1
        """
    @typing.overload
    def SetText(self, lines: list[str]) -> TextBox:
        """
        one text per line
        """
    @typing.overload
    def SetText(self, font: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> TextBox:
        ...
    def SetTextAlign(self, align: int) -> TextBox:
        """
        ROOT's alignment, tens: left, centre, right (1 to 3), units: bottom, middle, top (1 to 3); a single line at a set position is aligned at that point, 21: centred above it (default: 12)
        """
    def SetTextAlpha(self, alpha: float) -> TextBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetTextColor(self, color: int | str | tuple[float, float, float]) -> TextBox:
        ...
    def SetTextFont(self, font: int) -> TextBox:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetTextSize(self, size: float) -> TextBox:
        """
        fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
        """
    def SetTransparent(self) -> TextBox:
        """
        no background fill
        """
    def SetUserCoordinates(self) -> TextBox:
        """
        position as axis values, size as fractions of the pad
        """
    def __copy__(self) -> TextBox:
        ...
    def __deepcopy__(self, memo: dict) -> TextBox:
        ...
class ImageBox:
    """
    An image (e.g. a logo) drawn in a pad. Its position is the upper left corner (in frame coordinates by default, or pad or user coordinates), as for texts; a size not given follows from the other one and the aspect ratio of the image.
    """
    def Print(self) -> None:
        ...
    def SetAutoPlacement(self, placement: box_placement_t = box_placement_t.best_corner) -> ImageBox:
        """
        placed where it covers no data, close to the best or the given corner of the frame
        """
    def SetFrameCoordinates(self) -> ImageBox:
        """
        position and size as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner (default)
        """
    def SetHeight(self, height: float) -> ImageBox:
        """
        fraction of the frame, with other coordinates of the pad; the width follows from the image unless set
        """
    def SetPadCoordinates(self) -> ImageBox:
        """
        position and size as fractions of the pad
        """
    def SetPosition(self, x: float, y: float) -> ImageBox:
        """
        upper left corner, fractions of the frame unless other coordinates are set
        """
    def SetUserCoordinates(self) -> ImageBox:
        """
        position as axis values, size as fractions of the pad
        """
    def SetWidth(self, width: float) -> ImageBox:
        """
        fraction of the frame, with other coordinates of the pad; the height follows from the image unless set
        """
    def __copy__(self) -> ImageBox:
        ...
    def __deepcopy__(self, memo: dict) -> ImageBox:
        ...
class StatsBox:
    """
    Placement and appearance of the statistics box of a data item (Data::SetStatsBox), whose content is set with Data::SetShowStats.
    """
    def Print(self) -> None:
        ...
    def SetAutoPlacement(self, placement: box_placement_t = box_placement_t.best_corner) -> StatsBox:
        """
        placed where it covers no data, close to the best or the given corner of the frame
        """
    def SetBorder(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> StatsBox:
        ...
    def SetBorderAlpha(self, alpha: float) -> StatsBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetBorderColor(self, color: int | str | tuple[float, float, float]) -> StatsBox:
        ...
    def SetBorderStyle(self, style: int) -> StatsBox:
        """
        as SetLineStyle
        """
    def SetBorderWidth(self, width: float) -> StatsBox:
        """
        pixels, whole numbers; 0: no border
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> StatsBox:
        ...
    def SetFillAlpha(self, alpha: float) -> StatsBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> StatsBox:
        ...
    def SetFillStyle(self, style: int) -> StatsBox:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetFrameCoordinates(self) -> StatsBox:
        """
        position and size as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner (default)
        """
    def SetLineSpacing(self, lineSpacing: float) -> StatsBox:
        """
        space between lines, in text heights (default: 0.3)
        """
    def SetMargin(self, margin: float) -> StatsBox:
        """
        space between border and text, fraction of the pad (legends and texts: 0.01)
        """
    def SetNoBox(self) -> StatsBox:
        """
        no background fill and no border
        """
    def SetPadCoordinates(self) -> StatsBox:
        """
        position and size as fractions of the pad
        """
    def SetPosition(self, x: float, y: float) -> StatsBox:
        """
        upper left corner, fractions of the frame unless other coordinates are set
        """
    def SetSize(self, width: float, height: float) -> StatsBox:
        """
        width and height, fractions of the frame, with other coordinates of the pad (default: fits the text)
        """
    def SetText(self, font: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> StatsBox:
        ...
    def SetTextAlpha(self, alpha: float) -> StatsBox:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetTextColor(self, color: int | str | tuple[float, float, float]) -> StatsBox:
        ...
    def SetTextFont(self, font: int) -> StatsBox:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetTextSize(self, size: float) -> StatsBox:
        """
        fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
        """
    def SetTransparent(self) -> StatsBox:
        """
        no background fill
        """
    def SetUserCoordinates(self) -> StatsBox:
        """
        position as axis values, size as fractions of the pad
        """
    def __copy__(self) -> StatsBox:
        ...
    def __deepcopy__(self, memo: dict) -> StatsBox:
        ...
    def __init__(self) -> None:
        ...
class Shape:
    """
    A shape drawn in a pad that is not data: a line, an arrow, a region, an ellipse or a polygon (Pad::AddLine, AddArrow, AddRegion, ...). It never enters the axis ranges, is not numbered with the data, takes no default colours and has no legend row.
    """
    def Print(self) -> None:
        ...
    def SetArc(self, phiMin: float, phiMax: float) -> Shape:
        """
        only this part of an ellipse, degrees (default: 0, 360)
        """
    def SetArrowHead(self, style: str) -> Shape:
        """
        option of TArrow, e.g. ">", "<|>", "-|>-" (default: "|>")
        """
    def SetArrowSize(self, size: float) -> Shape:
        """
        size of the head as in ROOT: its length is 0.7 times this fraction of the longer side of the plot (default: 0.03)
        """
    def SetBehindData(self) -> Shape:
        """
        drawn before the data instead of after them
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Shape:
        ...
    def SetFillAlpha(self, alpha: float) -> Shape:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> Shape:
        ...
    def SetFillStyle(self, style: int) -> Shape:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetFrameCoordinates(self) -> Shape:
        """
        positions and radii as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner
        """
    def SetLine(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Shape:
        ...
    def SetLineAlpha(self, alpha: float) -> Shape:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetLineColor(self, color: int | str | tuple[float, float, float]) -> Shape:
        ...
    def SetLineStyle(self, style: int) -> Shape:
        """
        ROOT's line style, e.g. kSolid, kDashed, kDotted
        """
    def SetLineWidth(self, width: float) -> Shape:
        """
        pixels, whole numbers (base plots: 5)
        """
    def SetOnTop(self) -> Shape:
        """
        drawn after legends and texts, which then do not avoid it
        """
    def SetPadCoordinates(self) -> Shape:
        """
        positions and radii as fractions of the pad
        """
    def SetRotation(self, theta: float) -> Shape:
        """
        of an ellipse, degrees
        """
    def SetUserCoordinates(self) -> Shape:
        """
        positions and radii as axis values (default)
        """
    def __copy__(self) -> Shape:
        ...
    def __deepcopy__(self, memo: dict) -> Shape:
        ...
class Data:
    """
    Data to draw: what is read, how it is modified and how it looks.
    """
    def ApplyStyle(self, style: Data | list[str] | tuple[str, ...]) -> Data:
        """
        takes over the look set in other data: colours, markers, lines, drawing option, legend row, ranges, ...
        """
    def AsRatio(self) -> Ratio:
        """
        for ratios got with plot[padID](dataID); throws for other data
        """
    def Cumulative(self, forward: bool = True) -> Data:
        """
        running sum of the bins of a 1d histogram, from the first bin or with false from the last
        """
    def Define(self, key: str, value: str) -> Data:
        """
        new column key for use in expressions, value: its C++ expression
        """
    def Density(self) -> Data:
        """
        probability density from counts: as DivideBinWidth and Normalize
        """
    def DivideBinWidth(self, divideBinWidth: bool = True) -> Data:
        """
        divides the contents by the bin widths (2d: areas)
        """
    def Efficiency1D(self, x: str | tuple, passed: str, weight: str | None = None) -> Data:
        """
        fraction of the rows in bins of x for which the expression passed is true, with binomial errors
        """
    def Efficiency2D(self, x: str | tuple, y: str | tuple, passed: str, weight: str | None = None) -> Data:
        """
        fraction of the rows in bins of x and y for which the expression passed is true
        """
    @typing.overload
    def Entries(self, nEntries: int) -> Data:
        """
        only the first rows
        """
    @typing.overload
    def Entries(self, entryMin: int, entryMax: int) -> Data:
        """
        only the rows from entryMin up to, not including, entryMax, counted from 0
        """
    def Filter(self, filter: str) -> Data:
        """
        keeps only rows passing the C++ expression, e.g. "abs(eta) < 0.8"; several calls: all must pass
        """
    def GetDataSource(self) -> str:
        ...
    def GetLegendEntry(self) -> LegendEntry:
        """
        legend row of the data, to change its look or place
        """
    @typing.overload
    def Join(self, tree: str, keys: list[str] = [], alias: str = '', keepUnmatched: bool = False) -> Data:
        """
        adds the columns of another tree, as "alias.column" (default alias: name of the tree) or "column"; without keys row by row, with keys (one or two integer columns) by equal values, for a tree of the same data source within each input; rows without a match are skipped, or kept with keepUnmatched: "alias.matched" tells them, their joined columns are NaN, 0 or empty
        """
    @typing.overload
    def Join(self, tree: list[str], keys: list[str] = [], alias: str = '', keepUnmatched: bool = False) -> Data:
        """
        adds the columns of another tree, as "alias.column" (default alias: name of the tree) or "column"; without keys row by row, with keys (one or two integer columns) by equal values, for a tree of the same data source within each input; rows without a match are skipped, or kept with keepUnmatched: "alias.matched" tells them, their joined columns are NaN, 0 or empty
        """
    @typing.overload
    def JoinByIndex(self, tree: str, indexColumn: str, alias: str = '', keepUnmatched: bool = False) -> Data:
        """
        as Join, for the row whose number indexColumn holds, counted within the joined tree of the same input, e.g. JoinByIndex("O2collision", "fIndexCollisions") for AO2D files; indexColumn may be a column of a tree joined before
        """
    @typing.overload
    def JoinByIndex(self, tree: list[str], indexColumn: str, alias: str = '', keepUnmatched: bool = False) -> Data:
        """
        as Join, for the row whose number indexColumn holds, counted within the joined tree of the same input, e.g. JoinByIndex("O2collision", "fIndexCollisions") for AO2D files; indexColumn may be a column of a tree joined before
        """
    @typing.overload
    def Normalize(self) -> Data:
        """
        sum of the bins becomes 1; with DivideBinWidth the area
        """
    @typing.overload
    def Normalize(self, min: float, max: float) -> Data:
        """
        as Normalize, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    @typing.overload
    def NormalizeArea(self) -> Data:
        """
        area (contents times bin widths) becomes 1, for data already divided by the bin widths; for counts use Density
        """
    @typing.overload
    def NormalizeArea(self, min: float, max: float) -> Data:
        """
        as NormalizeArea, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    def NormalizeColumns(self) -> Data:
        """
        2d histograms: sum of the bins at each x becomes 1
        """
    def NormalizeRows(self) -> Data:
        """
        2d histograms: sum of the bins at each y becomes 1
        """
    @typing.overload
    def NormalizeToMaximum(self) -> Data:
        """
        highest bin becomes 1
        """
    @typing.overload
    def NormalizeToMaximum(self, min: float, max: float) -> Data:
        """
        as NormalizeToMaximum, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    def Print(self) -> None:
        ...
    @typing.overload
    def Profile(self, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Data:
        """
        mean of the only axis besides dims, along the axes dims; ranges as for Project
        """
    @typing.overload
    def Profile(self, averagedAxis: int, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Data:
        """
        mean of averagedAxis along the axes dims; ranges as for Project
        """
    @typing.overload
    def Profile(self, dataDims: typing.Sequence[str | tuple], profile: str, weight: str | None = None) -> Data:
        """
        mean of the column profile in bins of one or two others; weight: expression each row counts with
        """
    def Profile1D(self, x: str | tuple, profile: str, weight: str | None = None) -> Data:
        """
        mean of the column profile in bins of x; weight: expression each row counts with
        """
    def Profile2D(self, x: str | tuple, y: str | tuple, profile: str, weight: str | None = None) -> Data:
        """
        mean of the column profile in bins of x and y; weight: expression each row counts with
        """
    @typing.overload
    def ProfileX(self) -> Data:
        """
        2d histograms: mean of y along x
        """
    @typing.overload
    def ProfileX(self, minY: float, maxY: float, unit: range_unit_t | None = None) -> Data:
        """
        as ProfileX, over this range in y; with bin_numbers as last argument in bins
        """
    @typing.overload
    def ProfileY(self) -> Data:
        """
        2d histograms: mean of x along y
        """
    @typing.overload
    def ProfileY(self, minX: float, maxX: float, unit: range_unit_t | None = None) -> Data:
        """
        as ProfileY, over this range in x; with bin_numbers as last argument in bins
        """
    @typing.overload
    def Project(self, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Data:
        """
        histogram along the axes dims (0: x, 1: y, ...); ranges (axis, min, max) of the others: axis values, or bin numbers with bin_numbers as last argument
        """
    @typing.overload
    def Project(self, dataDims: typing.Sequence[str | tuple], weight: str | None = None) -> Data:
        """
        histogram of up to three columns of a tree or table; weight: expression each row counts with
        """
    def Project1D(self, x: str | tuple, weight: str | None = None) -> Data:
        """
        histogram of a column or expression of a tree or table, e.g. "sqrt(x*x + y*y)"; weight: expression each row counts with
        """
    def Project2D(self, x: str | tuple, y: str | tuple, weight: str | None = None) -> Data:
        """
        2d histogram of two columns or expressions; weight: expression each row counts with
        """
    @typing.overload
    def ProjectX(self) -> Data:
        """
        onto x, over all y (and z)
        """
    @typing.overload
    def ProjectX(self, minY: float, maxY: float, unit: range_unit_t | None = None) -> Data:
        """
        onto x, over this range in y; with bin_numbers as last argument in bins
        """
    @typing.overload
    def ProjectY(self) -> Data:
        """
        onto y, over all x (and z)
        """
    @typing.overload
    def ProjectY(self, minX: float, maxX: float, unit: range_unit_t | None = None) -> Data:
        """
        onto y, over this range in x; with bin_numbers as last argument in bins
        """
    @typing.overload
    def RebinX(self, nGroup: int) -> Data:
        """
        merges groups of this many bins
        """
    @typing.overload
    def RebinX(self, edges: typing.Sequence[float]) -> Data:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    def RebinXY(self, nGroupX: int, nGroupY: int) -> Data:
        """
        as RebinX and RebinY
        """
    def RebinXYZ(self, nGroupX: int, nGroupY: int, nGroupZ: int) -> Data:
        """
        as RebinX, RebinY and RebinZ
        """
    @typing.overload
    def RebinY(self, nGroup: int) -> Data:
        """
        merges groups of this many bins
        """
    @typing.overload
    def RebinY(self, edges: typing.Sequence[float]) -> Data:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    @typing.overload
    def RebinZ(self, nGroup: int) -> Data:
        """
        merges groups of this many bins
        """
    @typing.overload
    def RebinZ(self, edges: typing.Sequence[float]) -> Data:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    def Scale(self, scaleFactor: float) -> Data:
        """
        multiplies the contents
        """
    def ScaleX(self, scaleFactor: float) -> Data:
        """
        multiplies the x values, e.g. to change the unit
        """
    def ScaleY(self, scaleFactor: float) -> Data:
        """
        multiplies the y values; 1d data: as Scale
        """
    def ScaleZ(self, scaleFactor: float) -> Data:
        """
        multiplies the z values; 2d data: as Scale
        """
    @typing.overload
    def Scatter(self, x: str, y: str) -> Data:
        """
        graph with a point per row of a tree or table, from columns or expressions
        """
    @typing.overload
    def Scatter(self, x: str, y: str, xErr: str, yErr: str) -> Data:
        """
        as Scatter(x, y), with symmetric errors
        """
    @typing.overload
    def Scatter(self, x: str, y: str, *, yErr: str) -> Data:
        ...
    @typing.overload
    def Scatter(self, x: str, y: str, xErrLow: str, xErrHigh: str, yErrLow: str, yErrHigh: str) -> Data:
        """
        as Scatter(x, y), with asymmetric errors
        """
    @typing.overload
    def Scatter(self, x: str, y: str, z: str) -> Data:
        """
        points in 3d (a 2d graph), e.g. drawn as points_colz or triangles
        """
    def SetAlpha(self, alpha: float) -> Data:
        """
        marker, line and fill, 0 (transparent) to 1 (opaque)
        """
    def SetColor(self, color: int | str | tuple[float, float, float]) -> Data:
        """
        marker, line and fill
        """
    @typing.overload
    def SetContours(self, contours: typing.Sequence[float]) -> Data:
        """
        colour levels at these values; the first map of the pad also sets those of the colour scale
        """
    @typing.overload
    def SetContours(self, nContours: int) -> Data:
        """
        number of equal colour levels
        """
    def SetDataSource(self, dataSource: str) -> Data:
        ...
    def SetDefinesFrame(self, define: bool = True) -> Data:
        """
        the axes follow this data instead of the first; the last one set in a pad wins
        """
    @typing.overload
    def SetDrawOption(self, drawOption: str) -> Data:
        """
        option string as in ROOT, e.g. "HIST C"
        """
    @typing.overload
    def SetDrawOption(self, optionAlias: draw_option_t) -> Data:
        """
        how the data is drawn, e.g. points, curve, band, colz
        """
    @typing.overload
    def SetDrawOption(self) -> Data:
        """
        removes the option set before, the default fits the data
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Data:
        ...
    def SetFillAlpha(self, alpha: float) -> Data:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> Data:
        ...
    def SetFillStyle(self, style: int) -> Data:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetKeepInputStyle(self, keep: bool = True) -> Data:
        """
        markers, lines and fills stored with the input win over the defaults of the pad
        """
    def SetLegend(self, legendID: int) -> Data:
        """
        number of the legend in the pad, counted from 1 (default: 1)
        """
    def SetLegendEntry(self, legendEntry: LegendEntry) -> Data:
        """
        look and place of the legend row, prepared before
        """
    def SetLegendLabel(self, legendLabel: str) -> Data:
        """
        text of the legend row, may hold values of the data: "mean = <mean[.2f]>"; "": no row
        """
    def SetLine(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Data:
        ...
    def SetLineAlpha(self, alpha: float) -> Data:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetLineColor(self, color: int | str | tuple[float, float, float]) -> Data:
        ...
    def SetLineStyle(self, style: int) -> Data:
        """
        ROOT's line style, e.g. kSolid, kDashed, kDotted
        """
    def SetLineWidth(self, width: float) -> Data:
        """
        pixels, whole numbers (base plots: 5)
        """
    def SetMarker(self, style: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Data:
        ...
    def SetMarkerAlpha(self, alpha: float) -> Data:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetMarkerColor(self, color: int | str | tuple[float, float, float]) -> Data:
        ...
    def SetMarkerSize(self, size: float) -> Data:
        """
        1 is 8 pixels (base plots: 1.4)
        """
    def SetMarkerStyle(self, style: int) -> Data:
        """
        ROOT's marker number, e.g. kFullCircle
        """
    def SetMaxRangeX(self, max: float) -> Data:
        """
        upper end only, the lower one stays as it is
        """
    def SetMaxRangeY(self, max: float) -> Data:
        """
        upper end only, the lower one stays as it is
        """
    def SetMinRangeX(self, min: float) -> Data:
        """
        lower end only, the upper one stays as it is
        """
    def SetMinRangeY(self, min: float) -> Data:
        """
        lower end only, the upper one stays as it is
        """
    def SetNpx(self, nx: int, ny: int | None = None) -> Data:
        """
        number of points a function is drawn with, in x and y (ROOT: 100 for 1d, 30 for 2d; AddFunction: 1000 for 1d)
        """
    @typing.overload
    def SetRangeX(self, min: float, max: float) -> Data:
        """
        draws the data only in this range
        """
    @typing.overload
    def SetRangeX(self) -> Data:
        """
        removes the range set before
        """
    @typing.overload
    def SetRangeY(self, min: float, max: float) -> Data:
        """
        draws the data only in this range; lines of a 1d histogram go on along its edge, its points are all drawn
        """
    @typing.overload
    def SetRangeY(self) -> Data:
        """
        removes the range set before
        """
    def SetShiftX(self, shift: float) -> Data:
        """
        draws the points beside their x position, by this fraction of the bin width (graphs: of the distance to the nearest point), e.g. 0.1
        """
    def SetShowStats(self, format: str = 'emr', title: str | None = None) -> Data:
        """
        statistics box of a histogram; letters of TStyle::SetOptStat, e.g. e entries, m mean, r standard deviation; title: its first line
        """
    def SetStatsBox(self, statsBox: StatsBox) -> Data:
        """
        place and look of the statistics box
        """
    def SetTextAngle(self, angle: float) -> Data:
        """
        angle of values written by text and points_text, 0 to 90 degrees
        """
    def SetTextFormat(self, textFormat: str) -> Data:
        """
        format of values written by text and points_text, e.g. ".2f" (default: "g")
        """
    def Smooth(self, nIterSmooth: int = 1) -> Data:
        """
        number of times ROOT's smoothing is applied (2d: only once)
        """
    def __call__(self, name: str, dataSource: str | None = None) -> Data:
        ...
    def __copy__(self) -> Data:
        ...
    def __deepcopy__(self, memo: dict) -> Data:
        ...
    @typing.overload
    def __init__(self) -> None:
        ...
    @typing.overload
    def __init__(self, name: str, dataSource: str = '', label: str | None = None) -> None:
        """
        without data source only as denominator of a ratio: that of the numerator
        """
    @typing.overload
    def __init__(self, other: Data | list[str] | tuple[str, ...]) -> None:
        ...
    @typing.overload
    def __init__(self, nameAndSource: list) -> None:
        ...
    @typing.overload
    def __init__(self, nameAndSource: tuple) -> None:
        ...
class Ratio(Data):
    """
    The ratio of two data: what is read for the numerator and the denominator, how they are divided and how the ratio looks.
    """
    def ApplyStyle(self, style: Data | list[str] | tuple[str, ...]) -> Ratio:
        """
        takes over the look set in other data: colours, markers, lines, drawing option, legend row, ranges, ...
        """
    def Both(self) -> Ratio:
        """
        modifiers and selections called after it act on numerator and denominator, before the division
        """
    def Cumulative(self, forward: bool = True) -> Ratio:
        """
        running sum of the bins of a 1d histogram, from the first bin or with false from the last
        """
    def Define(self, key: str, value: str) -> Ratio:
        """
        new column key for use in expressions, value: its C++ expression
        """
    def Denom(self) -> Ratio:
        """
        modifiers and selections called after it act on the denominator, before the division
        """
    def Density(self) -> Ratio:
        """
        probability density from counts: as DivideBinWidth and Normalize
        """
    def DivideBinWidth(self, divideBinWidth: bool = True) -> Ratio:
        """
        divides the contents by the bin widths (2d: areas)
        """
    def Efficiency1D(self, x: str | tuple, passed: str, weight: str | None = None) -> Ratio:
        """
        fraction of the rows in bins of x for which the expression passed is true, with binomial errors
        """
    def Efficiency2D(self, x: str | tuple, y: str | tuple, passed: str, weight: str | None = None) -> Ratio:
        """
        fraction of the rows in bins of x and y for which the expression passed is true
        """
    @typing.overload
    def Entries(self, nEntries: int) -> Ratio:
        """
        only the first rows
        """
    @typing.overload
    def Entries(self, entryMin: int, entryMax: int) -> Ratio:
        """
        only the rows from entryMin up to, not including, entryMax, counted from 0
        """
    def Filter(self, filter: str) -> Ratio:
        """
        keeps only rows passing the C++ expression, e.g. "abs(eta) < 0.8"; several calls: all must pass
        """
    def GetLegendEntry(self) -> LegendEntry:
        """
        legend row of the data, to change its look or place
        """
    @typing.overload
    def Join(self, tree: str, keys: list[str] = [], alias: str = '', keepUnmatched: bool = False) -> Ratio:
        """
        adds the columns of another tree, as "alias.column" (default alias: name of the tree) or "column"; without keys row by row, with keys (one or two integer columns) by equal values, for a tree of the same data source within each input; rows without a match are skipped, or kept with keepUnmatched: "alias.matched" tells them, their joined columns are NaN, 0 or empty
        """
    @typing.overload
    def Join(self, tree: list[str], keys: list[str] = [], alias: str = '', keepUnmatched: bool = False) -> Ratio:
        """
        adds the columns of another tree, as "alias.column" (default alias: name of the tree) or "column"; without keys row by row, with keys (one or two integer columns) by equal values, for a tree of the same data source within each input; rows without a match are skipped, or kept with keepUnmatched: "alias.matched" tells them, their joined columns are NaN, 0 or empty
        """
    @typing.overload
    def JoinByIndex(self, tree: str, indexColumn: str, alias: str = '', keepUnmatched: bool = False) -> Ratio:
        """
        as Join, for the row whose number indexColumn holds, counted within the joined tree of the same input, e.g. JoinByIndex("O2collision", "fIndexCollisions") for AO2D files; indexColumn may be a column of a tree joined before
        """
    @typing.overload
    def JoinByIndex(self, tree: list[str], indexColumn: str, alias: str = '', keepUnmatched: bool = False) -> Ratio:
        """
        as Join, for the row whose number indexColumn holds, counted within the joined tree of the same input, e.g. JoinByIndex("O2collision", "fIndexCollisions") for AO2D files; indexColumn may be a column of a tree joined before
        """
    @typing.overload
    def Normalize(self) -> Ratio:
        """
        sum of the bins becomes 1; with DivideBinWidth the area
        """
    @typing.overload
    def Normalize(self, min: float, max: float) -> Ratio:
        """
        as Normalize, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    @typing.overload
    def NormalizeArea(self) -> Ratio:
        """
        area (contents times bin widths) becomes 1, for data already divided by the bin widths; for counts use Density
        """
    @typing.overload
    def NormalizeArea(self, min: float, max: float) -> Ratio:
        """
        as NormalizeArea, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    def NormalizeColumns(self) -> Ratio:
        """
        2d histograms: sum of the bins at each x becomes 1
        """
    def NormalizeRows(self) -> Ratio:
        """
        2d histograms: sum of the bins at each y becomes 1
        """
    @typing.overload
    def NormalizeToMaximum(self) -> Ratio:
        """
        highest bin becomes 1
        """
    @typing.overload
    def NormalizeToMaximum(self, min: float, max: float) -> Ratio:
        """
        as NormalizeToMaximum, but only the bins (points) in this x range count; an infinite limit leaves its side open
        """
    def Numer(self) -> Ratio:
        """
        modifiers and selections called after it act on the numerator, before the division
        """
    def Print(self) -> None:
        ...
    @typing.overload
    def Profile(self, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Ratio:
        """
        mean of the only axis besides dims, along the axes dims; ranges as for Project
        """
    @typing.overload
    def Profile(self, averagedAxis: int, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Ratio:
        """
        mean of averagedAxis along the axes dims; ranges as for Project
        """
    @typing.overload
    def Profile(self, dataDims: typing.Sequence[str | tuple], profile: str, weight: str | None = None) -> Ratio:
        """
        mean of the column profile in bins of one or two others; weight: expression each row counts with
        """
    def Profile1D(self, x: str | tuple, profile: str, weight: str | None = None) -> Ratio:
        """
        mean of the column profile in bins of x; weight: expression each row counts with
        """
    def Profile2D(self, x: str | tuple, y: str | tuple, profile: str, weight: str | None = None) -> Ratio:
        """
        mean of the column profile in bins of x and y; weight: expression each row counts with
        """
    @typing.overload
    def ProfileX(self) -> Ratio:
        """
        2d histograms: mean of y along x
        """
    @typing.overload
    def ProfileX(self, minY: float, maxY: float, unit: range_unit_t | None = None) -> Ratio:
        """
        as ProfileX, over this range in y; with bin_numbers as last argument in bins
        """
    @typing.overload
    def ProfileY(self) -> Ratio:
        """
        2d histograms: mean of x along y
        """
    @typing.overload
    def ProfileY(self, minX: float, maxX: float, unit: range_unit_t | None = None) -> Ratio:
        """
        as ProfileY, over this range in x; with bin_numbers as last argument in bins
        """
    @typing.overload
    def Project(self, dims: typing.Sequence[int], ranges: typing.Sequence[tuple[int, float, float]] = [], unit: range_unit_t | None = None) -> Ratio:
        """
        histogram along the axes dims (0: x, 1: y, ...); ranges (axis, min, max) of the others: axis values, or bin numbers with bin_numbers as last argument
        """
    @typing.overload
    def Project(self, dataDims: typing.Sequence[str | tuple], weight: str | None = None) -> Ratio:
        """
        histogram of up to three columns of a tree or table; weight: expression each row counts with
        """
    def Project1D(self, x: str | tuple, weight: str | None = None) -> Ratio:
        """
        histogram of a column or expression of a tree or table, e.g. "sqrt(x*x + y*y)"; weight: expression each row counts with
        """
    def Project2D(self, x: str | tuple, y: str | tuple, weight: str | None = None) -> Ratio:
        """
        2d histogram of two columns or expressions; weight: expression each row counts with
        """
    @typing.overload
    def ProjectX(self) -> Ratio:
        """
        onto x, over all y (and z)
        """
    @typing.overload
    def ProjectX(self, minY: float, maxY: float, unit: range_unit_t | None = None) -> Ratio:
        """
        onto x, over this range in y; with bin_numbers as last argument in bins
        """
    @typing.overload
    def ProjectY(self) -> Ratio:
        """
        onto y, over all x (and z)
        """
    @typing.overload
    def ProjectY(self, minX: float, maxX: float, unit: range_unit_t | None = None) -> Ratio:
        """
        onto y, over this range in x; with bin_numbers as last argument in bins
        """
    @typing.overload
    def RebinX(self, nGroup: int) -> Ratio:
        """
        data modifiers: act on the ratio itself (default), or on numerator and/or denominator before the division a braced list ({2}: groups of 2 bins as for Data, {0, 1, 5}: edges) is no argument the templates above can deduce
        """
    @typing.overload
    def RebinX(self, edges: typing.Sequence[float]) -> Ratio:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    def RebinXY(self, nGroupX: int, nGroupY: int) -> Ratio:
        """
        as RebinX and RebinY
        """
    def RebinXYZ(self, nGroupX: int, nGroupY: int, nGroupZ: int) -> Ratio:
        """
        as RebinX, RebinY and RebinZ
        """
    @typing.overload
    def RebinY(self, nGroup: int) -> Ratio:
        """
        merges groups of this many bins
        """
    @typing.overload
    def RebinY(self, edges: typing.Sequence[float]) -> Ratio:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    @typing.overload
    def RebinZ(self, nGroup: int) -> Ratio:
        """
        merges groups of this many bins
        """
    @typing.overload
    def RebinZ(self, edges: typing.Sequence[float]) -> Ratio:
        """
        merges the bins between these edges, which must be bin edges of the input
        """
    def Result(self) -> Ratio:
        """
        modifiers called after it act on the ratio itself (default)
        """
    def Scale(self, scaleFactor: float) -> Ratio:
        """
        multiplies the contents
        """
    def ScaleX(self, scaleFactor: float) -> Ratio:
        """
        multiplies the x values, e.g. to change the unit
        """
    def ScaleY(self, scaleFactor: float) -> Ratio:
        """
        multiplies the y values; 1d data: as Scale
        """
    def ScaleZ(self, scaleFactor: float) -> Ratio:
        """
        multiplies the z values; 2d data: as Scale
        """
    @typing.overload
    def Scatter(self, x: str, y: str) -> Ratio:
        """
        graph with a point per row of a tree or table, from columns or expressions
        """
    @typing.overload
    def Scatter(self, x: str, y: str, xErr: str, yErr: str) -> Ratio:
        """
        as Scatter(x, y), with symmetric errors
        """
    @typing.overload
    def Scatter(self, x: str, y: str, *, yErr: str) -> Ratio:
        ...
    @typing.overload
    def Scatter(self, x: str, y: str, xErrLow: str, xErrHigh: str, yErrLow: str, yErrHigh: str) -> Ratio:
        """
        as Scatter(x, y), with asymmetric errors
        """
    def SetAlpha(self, alpha: float) -> Ratio:
        """
        marker, line and fill, 0 (transparent) to 1 (opaque)
        """
    def SetColor(self, color: int | str | tuple[float, float, float]) -> Ratio:
        """
        marker, line and fill
        """
    @typing.overload
    def SetContours(self, contours: typing.Sequence[float]) -> Ratio:
        """
        colour levels at these values; the first map of the pad also sets those of the colour scale
        """
    @typing.overload
    def SetContours(self, nContours: int) -> Ratio:
        """
        number of equal colour levels
        """
    def SetCorrelated(self, correlated: bool = True) -> Ratio:
        """
        numerator is part of the denominator, e.g. after a cut: binomial errors
        """
    def SetDataSource(self, dataSource: str) -> Ratio:
        ...
    def SetDefinesFrame(self, define: bool = True) -> Ratio:
        """
        the axes follow this data instead of the first; the last one set in a pad wins
        """
    @typing.overload
    def SetDrawOption(self, drawOption: str) -> Ratio:
        """
        option string as in ROOT, e.g. "HIST C"
        """
    @typing.overload
    def SetDrawOption(self, optionAlias: draw_option_t) -> Ratio:
        """
        how the data is drawn, e.g. points, curve, band, colz
        """
    @typing.overload
    def SetDrawOption(self) -> Ratio:
        """
        removes the option set before, the default fits the data
        """
    def SetErrors(self, errors: ratio_errors_t) -> Ratio:
        """
        whose errors the ratio shows: both_errors (default), numer_errors or denom_errors
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Ratio:
        ...
    def SetFillAlpha(self, alpha: float) -> Ratio:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> Ratio:
        ...
    def SetFillStyle(self, style: int) -> Ratio:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetKeepInputStyle(self, keep: bool = True) -> Ratio:
        """
        markers, lines and fills stored with the input win over the defaults of the pad
        """
    def SetLegend(self, legendID: int) -> Ratio:
        """
        number of the legend in the pad, counted from 1 (default: 1)
        """
    def SetLegendEntry(self, legendEntry: LegendEntry) -> Ratio:
        """
        a template cannot take a braced list ({r, g, b}, {...}, {}): the setters with such parameters also exist with their types
        """
    def SetLegendLabel(self, legendLabel: str) -> Ratio:
        """
        text of the legend row, may hold values of the data: "mean = <mean[.2f]>"; "": no row
        """
    def SetLine(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Ratio:
        ...
    def SetLineAlpha(self, alpha: float) -> Ratio:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetLineColor(self, color: int | str | tuple[float, float, float]) -> Ratio:
        ...
    def SetLineStyle(self, style: int) -> Ratio:
        """
        ROOT's line style, e.g. kSolid, kDashed, kDotted
        """
    def SetLineWidth(self, width: float) -> Ratio:
        """
        pixels, whole numbers (base plots: 5)
        """
    def SetMarker(self, style: int, size: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Ratio:
        ...
    def SetMarkerAlpha(self, alpha: float) -> Ratio:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetMarkerColor(self, color: int | str | tuple[float, float, float]) -> Ratio:
        ...
    def SetMarkerSize(self, size: float) -> Ratio:
        """
        1 is 8 pixels (base plots: 1.4)
        """
    def SetMarkerStyle(self, style: int) -> Ratio:
        """
        ROOT's marker number, e.g. kFullCircle
        """
    def SetMaxRangeX(self, max: float) -> Ratio:
        """
        upper end only, the lower one stays as it is
        """
    def SetMaxRangeY(self, max: float) -> Ratio:
        """
        upper end only, the lower one stays as it is
        """
    def SetMinRangeX(self, min: float) -> Ratio:
        """
        lower end only, the upper one stays as it is
        """
    def SetMinRangeY(self, min: float) -> Ratio:
        """
        lower end only, the upper one stays as it is
        """
    def SetNpx(self, nx: int, ny: int | None = None) -> Ratio:
        """
        number of points a function is drawn with, in x and y (ROOT: 100 for 1d, 30 for 2d; AddFunction: 1000 for 1d)
        """
    @typing.overload
    def SetRangeX(self, min: float, max: float) -> Ratio:
        """
        draws the data only in this range
        """
    @typing.overload
    def SetRangeX(self) -> Ratio:
        """
        removes the range set before
        """
    @typing.overload
    def SetRangeY(self, min: float, max: float) -> Ratio:
        """
        draws the data only in this range; lines of a 1d histogram go on along its edge, its points are all drawn
        """
    @typing.overload
    def SetRangeY(self) -> Ratio:
        """
        removes the range set before
        """
    def SetShiftX(self, shift: float) -> Ratio:
        """
        draws the points beside their x position, by this fraction of the bin width (graphs: of the distance to the nearest point), e.g. 0.1
        """
    def SetShowStats(self, format: str = 'emr', title: str | None = None) -> Ratio:
        """
        statistics box of a histogram; letters of TStyle::SetOptStat, e.g. e entries, m mean, r standard deviation; title: its first line
        """
    def SetStatsBox(self, statsBox: StatsBox) -> Ratio:
        """
        place and look of the statistics box
        """
    def SetTextAngle(self, angle: float) -> Ratio:
        """
        angle of values written by text and points_text, 0 to 90 degrees
        """
    def SetTextFormat(self, textFormat: str) -> Ratio:
        """
        format of values written by text and points_text, e.g. ".2f" (default: "g")
        """
    def Smooth(self, nIterSmooth: int = 1) -> Ratio:
        """
        number of times ROOT's smoothing is applied (2d: only once)
        """
    def __copy__(self) -> Ratio:
        ...
    def __deepcopy__(self, memo: dict) -> Ratio:
        ...
    @typing.overload
    def __init__(self, numerator: Data | list[str] | tuple[str, ...], denominator: Data | list[str] | tuple[str, ...]) -> None:
        """
        looks like the numerator; without a data source the denominator takes that of the numerator
        """
    @typing.overload
    def __init__(self, numeratorRef: tuple[int, int], denominatorRef: tuple[int, int]) -> None:
        """
        data drawn in the plot the ratio is added to, given as {pad, data}
        """
    @typing.overload
    def __init__(self, numeratorRef: tuple[int, int], denominator: Data | list[str] | tuple[str, ...]) -> None:
        ...
    @typing.overload
    def __init__(self, numerator: Data | list[str] | tuple[str, ...], denominatorRef: tuple[int, int]) -> None:
        ...
    @typing.overload
    def __init__(self, other: Ratio) -> None:
        ...
    @typing.overload
    def __init__(self, numeratorName: str, numeratorDataSource: str, denominatorName: str, denominatorDataSource: str, label: str | None = None) -> None:
        ...
class Axis:
    """
    An axis of a pad: its range, title, labels and ticks.
    """
    def Print(self) -> None:
        ...
    def SetAxisAlpha(self, alpha: float) -> Axis:
        """
        line and ticks only, 0 (transparent) to 1 (opaque)
        """
    def SetAxisColor(self, color: int | str | tuple[float, float, float]) -> Axis:
        """
        line and ticks only
        """
    def SetColor(self, color: int | str | tuple[float, float, float]) -> Axis:
        """
        line, ticks, labels and title
        """
    def SetColorScaleOffset(self, offset: float) -> Axis:
        """
        distance of the colour scale from the frame, fraction of the pad width; only Z, C for a 3d histogram (ROOT: 0.005)
        """
    def SetColorScaleWidth(self, width: float) -> Axis:
        """
        width of the colour scale, fraction of the pad width; only Z, C for a 3d histogram (ROOT: 0.045)
        """
    def SetGrid(self, isGrid: bool = True) -> Axis:
        """
        lines across the frame at the main ticks; only X and Y
        """
    def SetHideClippedLabels(self, hide: bool = True) -> Axis:
        """
        leaves out labels that would reach beyond the pad, e.g. where two pads touch (base plots: on)
        """
    def SetLabelAlpha(self, alpha: float) -> Axis:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetLabelAngle(self, angle: float) -> Axis:
        """
        degrees, counter-clockwise; only for text labels of the bins of an x axis
        """
    def SetLabelCenter(self, center: bool = True) -> Axis:
        """
        between the ticks instead of at them
        """
    def SetLabelColor(self, color: int | str | tuple[float, float, float]) -> Axis:
        ...
    def SetLabelFont(self, font: int) -> Axis:
        """
        as SetTitleFont
        """
    def SetLabelOffset(self, offset: float) -> Axis:
        """
        distance from the axis, fraction of the pad (ROOT: 0.005)
        """
    def SetLabelSize(self, size: float) -> Axis:
        """
        as SetTitleSize, 0: no labels
        """
    def SetLabels(self, labels: typing.Sequence[tuple[float, str]] = []) -> Axis:
        """
        ticks and labels only at these values, e.g. {{0., "0"}, {3.14159, "#pi"}}, empty text: only the tick, no argument: automatic again; only X and Y
        """
    def SetLog(self, isLog: bool = True) -> Axis:
        """
        shows only positive values
        """
    def SetMaxDigits(self, maxDigits: int) -> Axis:
        """
        longer numbers are written with a common power of ten at the end of the axis (ROOT: 5, base plots: 3)
        """
    def SetMaxRange(self, max: float) -> Axis:
        """
        upper end only, the lower one stays as it is
        """
    def SetMinRange(self, min: float) -> Axis:
        """
        lower end only, the upper one stays as it is
        """
    def SetMoreLogLabels(self, isMoreLogLabels: bool = True) -> Axis:
        """
        log axis: labels also at 2 to 9 times the powers of ten, where they do not overlap
        """
    def SetMoreLogLabelsIfFew(self, isMoreLogLabelsIfFew: bool = True) -> Axis:
        """
        as SetMoreLogLabels, only if the range holds fewer than three powers of ten; SetMoreLogLabels wins if set (base plots: on for X)
        """
    def SetNoExponent(self, isNoExponent: bool = True) -> Axis:
        """
        numbers written out: 20000 instead of 20 with a common power of ten, log axis: 0.01 instead of 10^{-2} (base plots: on for X)
        """
    def SetNumDivisions(self, numDivisions: int) -> Axis:
        """
        510: about 10 intervals of 5 small ones each, at round values; -510: exactly 10 and 5 (ROOT: 510)
        """
    def SetOppositeTicks(self, isOppositeTicks: bool = True) -> Axis:
        """
        ticks also on the opposite side of the frame; only X and Y (base plots: on)
        """
    @typing.overload
    def SetRange(self, min: float, max: float) -> Axis:
        """
        without a range the axis follows the data
        """
    @typing.overload
    def SetRange(self) -> Axis:
        """
        removes the range set before
        """
    def SetRoomAboveMax(self, frameFraction: float) -> Axis:
        """
        free space above the data, fraction of the frame: 0.3 leaves the upper 30 % empty, e.g. for a legend (not used if the maximum is set)
        """
    def SetRoomBelowMin(self, frameFraction: float) -> Axis:
        """
        free space below the data, fraction of the frame (not used if the minimum is set)
        """
    def SetTickLength(self, tickLength: float) -> Axis:
        """
        fraction of the frame, negative: ticks to the outside (ROOT: 0.03)
        """
    def SetTickOrientation(self, tickOrientation: str) -> Axis:
        """
        side of the ticks, "+-": both; X: "+" inside, "-" outside, Y: the other way round
        """
    def SetTimeFormat(self, timeFormat: str) -> Axis:
        """
        shows values in seconds as time, e.g. "%H:%M"; they count from 1995, or from 1970 (unix time) with "%F1970-01-01 00:00:00" at the end
        """
    def SetTitle(self, title: str) -> Axis:
        """
        written as in ROOT, e.g. "#it{p}_{T} (GeV/#it{c})"; without it the title stored with the data is shown
        """
    def SetTitleAlpha(self, alpha: float) -> Axis:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetTitleCenter(self, center: bool = True) -> Axis:
        """
        in the middle of the axis instead of at its end
        """
    def SetTitleColor(self, color: int | str | tuple[float, float, float]) -> Axis:
        ...
    def SetTitleFont(self, font: int) -> Axis:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetTitleOffset(self, offset: float) -> Axis:
        """
        distance from the axis in units of 1.6 title sizes (ROOT: 1); Y and Z: 0 places it next to the widest label
        """
    def SetTitleSize(self, size: float) -> Axis:
        """
        fraction of the shorter side of the pad, e.g. 0.05, or pixels for fonts ending in 3, e.g. 43; 0: no title
        """
    def __copy__(self) -> Axis:
        ...
    def __deepcopy__(self, memo: dict) -> Axis:
        ...
class Pad:
    """
    A part of a plot with its own axes, data, legends and texts.
    """
    def AcceptHint(self, id: str) -> Pad:
        """
        the hint with this id (printed after it) is meant and not given again for this pad; pad 0: for all pads
        """
    def AddArrow(self, pos1: tuple[float, float], pos2: tuple[float, float]) -> Shape:
        """
        from pos1 to pos2 in axis values, not cut at the frame
        """
    @typing.overload
    def AddData(self, name: str, dataSource: str, label: str | None = None) -> Data:
        """
        label: text of its legend row, may hold values of the data: "mean = <mean[.2f]>"
        """
    @typing.overload
    def AddData(self, data: Data | list[str] | tuple[str, ...], label: str | None = None) -> Data:
        """
        data prepared before, e.g. from a template
        """
    def AddEllipse(self, center: tuple[float, float], radiusX: float, radiusY: float) -> Shape:
        """
        centre and radii in axis values
        """
    def AddFunction(self, function: str, label: str | None = None) -> Data:
        """
        formula as for a TF1, e.g. "sin(x)/x"; of x and y: a 2d function
        """
    def AddHorizontalLine(self, y: float) -> Shape:
        """
        over the width of the frame
        """
    @typing.overload
    def AddImage(self, xPos: float, yPos: float, path: str) -> ImageBox:
        """
        image file (png, jpg, ...), upper left corner, fractions of the frame; default width: 0.2 of the frame
        """
    @typing.overload
    def AddImage(self, placement: box_placement_t, path: str) -> ImageBox:
        """
        image file, as close as possible to this corner of the frame
        """
    @typing.overload
    def AddImage(self, path: str) -> ImageBox:
        """
        image file, placed automatically where it covers no data
        """
    @typing.overload
    def AddLegend(self, xPos: float, yPos: float, title: str | None = None) -> LegendBox:
        """
        upper left corner, fractions of the frame; its rows are the data with a label
        """
    @typing.overload
    def AddLegend(self, placement: box_placement_t, title: str | None = None) -> LegendBox:
        """
        as close as possible to this corner of the frame; its rows are the data with a label
        """
    @typing.overload
    def AddLegend(self, title: str | None = None) -> LegendBox:
        """
        placed automatically where it covers no data; its rows are the data with a label
        """
    def AddLine(self, pos1: tuple[float, float], pos2: tuple[float, float]) -> Shape:
        """
        from pos1 to pos2 in axis values, not cut at the frame
        """
    @typing.overload
    def AddPoints(self, x: typing.Sequence[float], y: typing.Sequence[float], label: str | None = None) -> Data:
        """
        points at (x[i], y[i])
        """
    @typing.overload
    def AddPoints(self, positions: typing.Sequence[tuple[float, float]], label: str | None = None) -> Data:
        """
        points given as pairs (x, y)
        """
    def AddPolygon(self, points: typing.Sequence[tuple[float, float]]) -> Shape:
        """
        corners in axis values, closed automatically, cut at the frame
        """
    @typing.overload
    def AddRatio(self, numeratorName: str, numeratorDataSource: str, denominatorName: str, denominatorDataSource: str, label: str | None = None) -> Ratio:
        """
        names and data sources of numerator and denominator
        """
    @typing.overload
    def AddRatio(self, numerator: Data | list[str] | tuple[str, ...], denominator: Data | list[str] | tuple[str, ...], label: str | None = None) -> Ratio:
        """
        looks like the numerator; without a data source the denominator takes that of the numerator
        """
    @typing.overload
    def AddRatio(self, numeratorRef: tuple[int, int], denominatorRef: tuple[int, int], label: str | None = None) -> Ratio:
        """
        of data drawn in the plot, given as {pad, data} (both counting from 1), e.g. AddRatio({1, 2}, {1, 1}): the inputs, selections, modifiers and look are those the data have when the plot is made; what is set on the ratio wins and leaves the data as they are
        """
    @typing.overload
    def AddRatio(self, numeratorRef: tuple[int, int], denominator: Data | list[str] | tuple[str, ...], label: str | None = None) -> Ratio:
        ...
    @typing.overload
    def AddRatio(self, numerator: Data | list[str] | tuple[str, ...], denominatorRef: tuple[int, int], label: str | None = None) -> Ratio:
        ...
    @typing.overload
    def AddRatio(self, ratio: Ratio, label: str | None = None) -> Ratio:
        """
        ratio prepared before
        """
    def AddRegion(self, pos1: tuple[float, float], pos2: tuple[float, float]) -> Shape:
        """
        rectangle between two corners in axis values, cut at the frame
        """
    def AddRegionX(self, x1: float, x2: float) -> Shape:
        """
        from x1 to x2 over the height of the frame
        """
    def AddRegionY(self, y1: float, y2: float) -> Shape:
        """
        from y1 to y2 over the width of the frame
        """
    @typing.overload
    def AddText(self, xPos: float, yPos: float, text: str) -> TextBox:
        """
        upper left corner, fractions of the frame
        """
    @typing.overload
    def AddText(self, xPos: float, yPos: float, lines: list[str]) -> TextBox:
        """
        upper left corner, fractions of the frame, one text per line
        """
    @typing.overload
    def AddText(self, text: str) -> TextBox:
        """
        placed automatically where it covers no data
        """
    @typing.overload
    def AddText(self, lines: list[str]) -> TextBox:
        """
        placed automatically where it covers no data, one text per line
        """
    @typing.overload
    def AddText(self, placement: box_placement_t, text: str) -> TextBox:
        """
        as close as possible to this corner of the frame
        """
    @typing.overload
    def AddText(self, placement: box_placement_t, lines: list[str]) -> TextBox:
        """
        as close as possible to this corner of the frame, one text per line
        """
    def AddVerticalLine(self, x: float) -> Shape:
        """
        over the height of the frame
        """
    def GetAxis(self, axis: str) -> Axis:
        """
        'X', 'Y', 'Z', or 'C' for the colour scale of a 3d histogram
        """
    def GetData(self, dataID: int) -> Data | Ratio:
        """
        number in the order added, counted from 1
        """
    def GetImage(self, imageID: int) -> ImageBox:
        """
        number in the order added, counted from 1
        """
    def GetLegend(self, legendID: int) -> LegendBox:
        """
        number in the order added, counted from 1
        """
    def GetShape(self, shapeID: int) -> Shape:
        """
        number in the order added, counted from 1
        """
    def GetText(self, textID: int) -> TextBox:
        """
        number in the order added, counted from 1
        """
    def Print(self) -> None:
        ...
    def SetBottomMargin(self, bottom: float) -> Pad:
        """
        fraction of the pad height
        """
    def SetDefaultAlpha(self, alpha: float) -> Pad:
        """
        of markers, lines and fills, 0 (transparent) to 1 (opaque)
        """
    def SetDefaultBoxCoordinates(self, coordinates: coordinates_t) -> Pad:
        """
        of legends, texts, statistics boxes and images that set none (default: frame_coordinates)
        """
    def SetDefaultCandleBoxRange(self, range: float) -> Pad:
        """
        fraction of the entries within the box of a candle (ROOT: 0.5)
        """
    def SetDefaultCandleWhiskerRange(self, range: float) -> Pad:
        """
        fraction of the entries within the whiskers of candle_minmax and candle_meanline (ROOT: 1)
        """
    @typing.overload
    def SetDefaultColors(self, colors: typing.Sequence[int | str | tuple[float, float, float]]) -> Pad:
        """
        for markers, lines and fills: one per data in the order added, then again from the first
        """
    @typing.overload
    def SetDefaultColors(self, rgbEndpoints: typing.Sequence[tuple[float, float, float, float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        for markers, lines and fills: gradient through (r, g, b, position), over nColors colours (default: one per data)
        """
    @typing.overload
    def SetDefaultColors(self, gradient: typing.Sequence[tuple[int | str | tuple[float, float, float], float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        for markers, lines and fills: gradient through (colour, position), over nColors colours (default: one per data)
        """
    def SetDefaultFillAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    @typing.overload
    def SetDefaultFillColors(self, colors: typing.Sequence[int | str | tuple[float, float, float]]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    @typing.overload
    def SetDefaultFillColors(self, rgbEndpoints: typing.Sequence[tuple[float, float, float, float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (r, g, b, position), over nColors colours (default: one per data)
        """
    @typing.overload
    def SetDefaultFillColors(self, gradient: typing.Sequence[tuple[int | str | tuple[float, float, float], float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (colour, position), over nColors colours (default: one per data)
        """
    def SetDefaultFillStyles(self, styles: typing.Sequence[int]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    def SetDefaultLineAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    @typing.overload
    def SetDefaultLineColors(self, colors: typing.Sequence[int | str | tuple[float, float, float]]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    @typing.overload
    def SetDefaultLineColors(self, rgbEndpoints: typing.Sequence[tuple[float, float, float, float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (r, g, b, position), over nColors colours (default: one per data)
        """
    @typing.overload
    def SetDefaultLineColors(self, gradient: typing.Sequence[tuple[int | str | tuple[float, float, float], float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (colour, position), over nColors colours (default: one per data)
        """
    def SetDefaultLineStyles(self, styles: typing.Sequence[int]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    def SetDefaultLineWidth(self, width: float) -> Pad:
        """
        pixels, whole numbers (base plots: 5)
        """
    def SetDefaultMarkerAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    @typing.overload
    def SetDefaultMarkerColors(self, colors: typing.Sequence[int | str | tuple[float, float, float]]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    @typing.overload
    def SetDefaultMarkerColors(self, rgbEndpoints: typing.Sequence[tuple[float, float, float, float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (r, g, b, position), over nColors colours (default: one per data)
        """
    @typing.overload
    def SetDefaultMarkerColors(self, gradient: typing.Sequence[tuple[int | str | tuple[float, float, float], float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (colour, position), over nColors colours (default: one per data)
        """
    def SetDefaultMarkerSize(self, size: float) -> Pad:
        """
        1 is 8 pixels (base plots: 1.4)
        """
    def SetDefaultMarkerStyles(self, styles: typing.Sequence[int]) -> Pad:
        """
        one per data in the order added, then again from the first
        """
    def SetDefaultShapeCoordinates(self, coordinates: coordinates_t) -> Pad:
        """
        of shapes that set none (default: user_coordinates)
        """
    def SetDefaultTextAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetDefaultTextColor(self, color: int | str | tuple[float, float, float]) -> Pad:
        ...
    def SetDefaultTextFont(self, font: int) -> Pad:
        """
        ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
        """
    def SetDefaultTextSize(self, size: float) -> Pad:
        """
        fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Pad:
        ...
    def SetFillAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> Pad:
        ...
    def SetFillStyle(self, style: int) -> Pad:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    @typing.overload
    def SetFrame(self, name: str, dataSource: str) -> Data:
        """
        data that only defines the axes: not drawn, not numbered
        """
    @typing.overload
    def SetFrame(self, data: Data | list[str] | tuple[str, ...]) -> Data:
        """
        data that only defines the axes: not drawn, not numbered
        """
    def SetFrameBorder(self, style: int, width: float, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Pad:
        ...
    def SetFrameBorderAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFrameBorderColor(self, color: int | str | tuple[float, float, float]) -> Pad:
        ...
    def SetFrameBorderStyle(self, style: int) -> Pad:
        """
        as SetLineStyle
        """
    def SetFrameBorderWidth(self, width: float) -> Pad:
        """
        pixels, whole numbers; 0: no border
        """
    def SetFrameFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Pad:
        ...
    def SetFrameFillAlpha(self, alpha: float) -> Pad:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFrameFillColor(self, color: int | str | tuple[float, float, float]) -> Pad:
        ...
    def SetFrameFillStyle(self, style: int) -> Pad:
        """
        as SetFillStyle
        """
    def SetFrameTransparent(self) -> Pad:
        """
        no fill inside the frame
        """
    def SetLeftMargin(self, left: float) -> Pad:
        """
        fraction of the pad width
        """
    def SetMargins(self, top: float, bottom: float, left: float, right: float) -> Pad:
        """
        space around the frame, fractions of the pad
        """
    @typing.overload
    def SetPalette(self, palette: int, alpha: float | None = None) -> Pad:
        """
        colours of 2d and 3d data: ROOT's palette, e.g. kBird; alpha: 0 (transparent) to 1 (opaque)
        """
    @typing.overload
    def SetPalette(self, rgbEndpoints: typing.Sequence[tuple[float, float, float, float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (r, g, b, position), all from 0 to 1 (default: 255 colours)
        """
    @typing.overload
    def SetPalette(self, gradient: typing.Sequence[tuple[int | str | tuple[float, float, float], float]], alpha: float | None = None, nColors: int | None = None) -> Pad:
        """
        gradient through (colour, position), positions from 0 to 1 (default: 255 colours)
        """
    def SetPosition(self, xlow: float, ylow: float, xup: float, yup: float) -> Pad:
        """
        lower left and upper right corner, fractions of the plot
        """
    def SetRedrawAxes(self, redraw: bool = True) -> Pad:
        """
        draws the axes again on top of the data, which may cover their ticks (base plots: on for 2d)
        """
    def SetRefFunc(self, refFunc: str) -> Data:
        """
        function drawn behind the data, e.g. "1" in a ratio pad; "": none, also not that of the base plot
        """
    def SetRightMargin(self, right: float) -> Pad:
        """
        fraction of the pad width
        """
    def SetTopMargin(self, top: float) -> Pad:
        """
        fraction of the pad height
        """
    def SetTransparent(self) -> Pad:
        """
        no background fill
        """
    def SetView(self, theta: float, phi: float) -> Pad:
        """
        direction of 3d views, degrees: theta above the x-y plane, phi around the z axis (ROOT: 30, 30)
        """
    def __call__(self, arg0: int) -> Data | Ratio:
        ...
    def __copy__(self) -> Pad:
        ...
    def __deepcopy__(self, memo: dict) -> Pad:
        ...
    def __getitem__(self, arg0: str) -> Axis:
        ...
    def __iadd__(self, arg0: Pad) -> Pad:
        ...
class Panel:
    """
    One axis frame of a layout. Sizes are given in units of the standard panel (see PanelLayout::SetPanelSize).
    """
    def ColorScale(self) -> Panel:
        """
        leaves room for a colour scale on the right
        """
    def SpacingAbove(self, pixel: float) -> Panel:
        """
        space to the touching panels above, pixels (default: that of the layout)
        """
    def SpacingLeft(self, pixel: float) -> Panel:
        """
        space to the touching panels on the left, pixels (default: that of the layout)
        """
    def Span(self, columns: int, rows: int = 1) -> Panel:
        """
        covers several columns or rows of the grid: listed once, where it starts, and left out in the rows below; its size follows from what it covers
        """
    def __copy__(self) -> Panel:
        ...
    def __deepcopy__(self, memo: dict) -> Panel:
        ...
    def __init__(self, width: float = 1.0, height: float = 1.0) -> None:
        """
        width and height, 1 is a standard panel
        """
class PanelLayout:
    """
    Arrangement of panels (rows from top to bottom, panels from left to right) and the lengths of the standard plot. All lengths are pixels of the plot at scale 1 (see srp screenscale and srp bitmapscale); a plot made from a layout has them in every panel, so that plots of different layouts look the same. Panels that touch share the axis between them (Plot::ShareAxis: x within a column, y within a row) and their inner labels and titles are hidden (a 3d view or a polar drawing shares no axis and keeps its own; a flat panel beside one keeps them hidden, with a hint); the outer title of a row (x) or column (y) of touching panels is drawn once for all of them (SetCommonTitles). All panels of a column share the width, all panels of a row the height (cells spanning several columns or rows excepted). The pads of the resulting plot are numbered in reading order, gaps and holes have no pad. Lengths are floating-point pixels of the canvas (the unit of ROOT's line widths and pixel fonts), the defaults are the proportions of the standard 788 x 788 pixel plot: text 0.04 x 788 = 31.52 pixel, axis titles 0.05 x 788 = 39.4, ... Note that ROOT renders text with whole-pixel font sizes (0.92 x size, rounded), so text sizes that differ by less than a pixel can render identically or jump by one pixel.
    """
    def SetColorScaleMargin(self, pixel: float) -> PanelLayout:
        """
        space on the right of a panel with colour scale, pixels (default: 268)
        """
    def SetColorScaleOffset(self, pixel: float) -> PanelLayout:
        """
        distance of the colour scale from the frame, pixels (default: 5.12)
        """
    def SetColorScaleWidth(self, pixel: float) -> PanelLayout:
        """
        width of the colour scale, pixels (default: 46.08)
        """
    def SetCommonTitles(self, common: bool = True) -> PanelLayout:
        """
        one title for touching panels in a row or column that have the same one (default: on)
        """
    def SetLabelOffset(self, pixel: float) -> PanelLayout:
        """
        distance of the labels from the axis, pixels (default: 3.94)
        """
    def SetLineWidth(self, width: float) -> PanelLayout:
        """
        pixels (default: 5)
        """
    def SetMargins(self, top: float, bottom: float, left: float, right: float) -> PanelLayout:
        """
        space around the panels, for labels and titles, pixels (default: 32, 118, 118, 32)
        """
    def SetMarkerSize(self, size: float) -> PanelLayout:
        """
        1 is 8 pixels (default: 1.4)
        """
    def SetPanelSize(self, pixel: float) -> PanelLayout:
        """
        frame of a standard panel, pixels (default: 638)
        """
    def SetPanelSpacing(self, pixel: float) -> PanelLayout:
        """
        space between touching panels, which still share their axes, pixels (default: 0)
        """
    def SetTextSize(self, pixel: float) -> PanelLayout:
        """
        axis labels, legends and texts, pixels (default: 31.52)
        """
    def SetTickLength(self, pixel: float) -> PanelLayout:
        """
        pixels (default: 19.15)
        """
    def SetTitleSize(self, pixel: float) -> PanelLayout:
        """
        axis titles, pixels (default: 39.4)
        """
    def SetXTitleOffset(self, pixel: float) -> PanelLayout:
        """
        distance of the middle of the title from the axis, pixels (default: 63.04)
        """
    def SetYTitleOffset(self, pixel: float) -> PanelLayout:
        """
        as SetXTitleOffset, 0: next to the widest label (default: 0)
        """
    def SetZTitleOffset(self, pixel: float) -> PanelLayout:
        """
        distance of the title from the colour scale, pixels, 0: next to the widest label (default: 0)
        """
    def __copy__(self) -> PanelLayout:
        ...
    def __deepcopy__(self, memo: dict) -> PanelLayout:
        ...
    @typing.overload
    def __init__(self, rows: typing.Sequence[typing.Sequence[Panel]] = ...) -> None:
        """
        rows of panels from top to bottom
        """
    @typing.overload
    def __init__(self, sizes: PanelLayout, rows: typing.Sequence[typing.Sequence[Panel]]) -> None:
        """
        sizes of another layout, other panels
        """
class BasePlotShape:
    """
    Proportions of the panels that PlotManager::MakeBasePlot arranges, in units of the standard panel.
    """
    def SetAspectRatio(self, ratio: float) -> BasePlotShape:
        """
        longer by shorter side of _wide and _tall panels (default: 1.618)
        """
    def SetRatioHeight(self, height: float) -> BasePlotShape:
        """
        height of the ratio panels, 1 is a standard panel (default: 0.37)
        """
    def __copy__(self) -> BasePlotShape:
        ...
    def __deepcopy__(self, memo: dict) -> BasePlotShape:
        ...
    def __init__(self) -> None:
        ...
class Plot:
    """
    A plot: its size, its pads and what is drawn in them.
    """
    def AppendGroup(self, subgroup: str) -> Plot:
        """
        adds a subgroup to the group
        """
    def GetGroup(self) -> str:
        ...
    def GetName(self) -> str:
        ...
    def GetPad(self, padID: int) -> Pad:
        """
        as plot[padID]
        """
    def Print(self) -> None:
        ...
    def SetBasePlot(self, basePlot: str) -> Plot:
        """
        name of the base plot the plot builds on
        """
    def SetDescription(self, description: str) -> Plot:
        """
        what the plot shows, in a sentence; listed with the plot
        """
    def SetDimensions(self, width: int, height: int, fixAspectRatio: bool = False) -> Plot:
        """
        size of the plot, pixels; fixAspectRatio: keeps the proportions when its window is resized
        """
    def SetFill(self, style: int, color: int | str | tuple[float, float, float], alpha: float = 1.0) -> Plot:
        ...
    def SetFillAlpha(self, alpha: float) -> Plot:
        """
        0 (transparent) to 1 (opaque)
        """
    def SetFillColor(self, color: int | str | tuple[float, float, float]) -> Plot:
        ...
    def SetFillStyle(self, style: int) -> Plot:
        """
        ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
        """
    def SetFixAspectRatio(self, fixAspectRatio: bool = True) -> Plot:
        """
        keeps the proportions when the window is resized
        """
    def SetGroup(self, group: str) -> Plot:
        """
        may have subgroups: "group/subgroup"
        """
    def SetHeight(self, height: int) -> Plot:
        """
        pixels
        """
    def SetName(self, name: str) -> Plot:
        ...
    def SetTransparent(self) -> Plot:
        """
        no background fill
        """
    def SetWidth(self, width: int) -> Plot:
        """
        pixels
        """
    def ShareAxis(self, axis: str, pads: typing.Sequence[int]) -> Plot:
        """
        the pads share range, log scale and time format of the axis ('X', 'Y' or 'Z'): what one of them (or pad 0) sets holds for all, without a range they show the union of their ranges; touching panels of a base plot share x per column and y per row already; a pad listed again leaves its earlier group, an empty list undoes all groups of the axis; 3d views (lego, surfaces) share only z, polar drawings nothing, 3d histograms share the range of their colour axis 'C' in a z group
        """
    def __add__(self, arg0: Plot) -> Plot:
        ...
    def __copy__(self) -> Plot:
        ...
    def __deepcopy__(self, memo: dict) -> Plot:
        ...
    def __getitem__(self, arg0: int) -> Pad:
        ...
    def __iadd__(self, arg0: Plot) -> Plot:
        ...
    @typing.overload
    def __init__(self, name: str, group: str = '', basePlot: str | None = None) -> None:
        """
        the group may have subgroups: "group/subgroup"
        """
    @typing.overload
    def __init__(self, name: str, layout: PanelLayout) -> None:
        """
        a base plot with the panels and sizes of the layout and the look of the shipped base plots
        """
    @typing.overload
    def __init__(self, other: Plot, name: str, group: str | None = None) -> None:
        """
        copy with another name and, if given, another group
        """
    def __iter__(self) -> None:
        ...
    def __setitem__(self, padID: int, pad: Pad) -> None:
        ...
class PlotManager:
    """
    The central object of a program: it holds the data sources and plots, saves them for the command plot and can make the plots itself.
    """
    class DataSource:
        """
        A data source as AddDataSource returns it: pm.AddDataSource("data", "run*.root").MergeInputs().
        """
        def MergeInputs(self, merge: bool = True) -> PlotManager.DataSource:
            """
            reads the inputs as if hadd had merged them, instead of only the first input holding the data: trees are chained, rows of tables appended, histograms, profiles and efficiencies added (counts, not normalised ones); graphs and functions still come from the first input
            """
    @staticmethod
    def MakeBasePlot(name: str = '1d', sizes: PanelLayout = ..., shape: BasePlotShape = ...) -> Plot:
        """
        base plots that look alike: text sizes, distances and line widths are the same in every panel of every layout; the name describes the panels: <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap], with type 1d, or 2d with room for a colour scale; _wide, _tall: longer panels; a grid of panels sharing their axes; _ratio: a ratio panel below each (only 1d); _gap: space between the panels, each with its own axes; e.g. 1d_ratio, 2d, 1d_wide, 1d_2x1_ratio; pads are numbered row by row; a 2d grid without gaps has one colour scale for all panels, in a pad after the first row (2d_2x2: panels 1, 2, 4, 5); sizes: other text sizes, margins, ..., e.g. PanelLayout().SetTextSize(24) (its panels are not used); shape: other proportions
        """
    def AddBasePlot(self, basePlot: Plot) -> None:
        """
        layout and defaults that plots build on, by its name
        """
    @typing.overload
    def AddColorOverview(self, name: str, group: str, basePlot: str, padID: int = 1) -> None:
        """
        plot showing the default colours of this base plot
        """
    @typing.overload
    def AddColorOverview(self, name: str, group: str, colors: typing.Sequence[int | str | tuple[float, float, float]] = []) -> None:
        """
        plot showing these colours with their numbers (default: those the data get)
        """
    def AddDataSource(self, dataSource: str, inputs: typing.Any, replace: bool = False) -> PlotManager.DataSource:
        """
        copies of these ROOT objects, a named list or directory becomes a folder
        """
    def AddPlot(self, plot: Plot) -> None:
        """
        needs a group; replaces a plot of the same name and group
        """
    def ClearCanvasRegistry(self) -> None:
        """
        forgets the plots made, so that they are not written again in mode root+
        """
    def ClearDataBuffer(self) -> None:
        """
        forgets the data read, to free memory or read it again
        """
    def ExpandInputs(self, dataSource: str) -> list[str]:
        """
        files read for a data source, with folders and wildcards replaced by what they stand for
        """
    def GeneratePlots(self, mode: str = 'show', name: str = '.+', group: str = '.+') -> bool:
        """
        mode of the command plot, e.g. "show" or "pdf"; name and group: regular expressions; false if a plot could not be made
        """
    def ListPlots(self) -> None:
        """
        prints name, group and description of the plots added
        """
    def LoadDataSources(self, file: str | None = None, replace: bool = False) -> None:
        """
        default file: that of the project; replace: removes what was added before instead of adding to it
        """
    def LoadPlots(self, name: str = '.+', group: str = '.+', file: str | None = None) -> bool:
        """
        name and group: regular expressions; default file: that of the project
        """
    def SaveDataSources(self, file: str | None = None) -> bool:
        """
        default file: that of the project
        """
    def SavePlots(self, name: str = '.+', group: str = '.+', file: str | None = None) -> bool:
        """
        name and group: regular expressions; default file: that of the project
        """
    def SaveProject(self) -> bool:
        """
        saves data sources and plots for the command plot, at the end of the program; false if something could not be saved
        """
    def SetDataRootFile(self, fileName: str) -> None:
        """
        name of the ROOT file written in mode data (default: "Data.root")
        """
    def SetOutputDirectory(self, path: str) -> None:
        """
        folder the plots are saved in
        """
    @typing.overload
    def Setting(self, name: str, defaultValue: bool, description: str = '') -> bool:
        """
        number set with srp set <project> <name> <value>, otherwise the default
        """
    @typing.overload
    def Setting(self, name: str, defaultValue: int, description: str = '') -> int:
        """
        number set with srp set <project> <name> <value>, otherwise the default
        """
    @typing.overload
    def Setting(self, name: str, defaultValue: float, description: str = '') -> float:
        """
        number set with srp set <project> <name> <value>, otherwise the default
        """
    @typing.overload
    def Setting(self, name: str, defaultValue: str, description: str = '', choices: list[str] = []) -> str:
        """
        text set with srp set <project> <name> <value>, otherwise the default; choices: the only values allowed
        """
    @typing.overload
    def Show(self, plot: Plot) -> None:
        """
        shows the plot below the cell of a Jupyter notebook, elsewhere in a window; neither adds it to the manager nor writes a file
        """
    @typing.overload
    def Show(self, *args, layout: str = '') -> None:
        """
        histograms, graphs and functions in one frame without a plot definition, e.g. Show(h1, h2), with a legend if there are several; 2d data alone; layout: name of a base plot (default: 1d, or 2d for 2d data), one with ratio divides them by the first, e.g. "1d_ratio"
        """
    def __init__(self, projectName: str = '') -> None:
        """
        name of the project given to srp; without one nothing is saved to a project
        """
@typing.overload
def ColorScale() -> Panel:
    """
    cell with one colour scale for all panels sharing the z axis (Plot::ShareAxis) with the panel on its left, or for that panel alone
    """
@typing.overload
def ColorScale(padID: int) -> Panel:
    """
    as ColorScale, for the pad with this number
    """
@typing.overload
def Empty() -> Panel:
    """
    cell without axes, a pad for texts; the panels around it show their axes towards it
    """
@typing.overload
def Empty(width: float, height: float) -> Panel:
    """
    as Empty, with a size of its own, e.g. a strip for a legend above three panels: Empty(1, 0.25).Span(3)
    """
def Function(formula: str, label: str | None = None) -> Data:
    """
    A function given by its formula as data, e.g. as numerator or denominator of a ratio.
    """
def Gap() -> Panel:
    """
    separates panels, which then keep their own axes: between the panels of a row, or as only cell of a row
    """
@typing.overload
def Hole() -> Panel:
    """
    as Empty, but without a pad (it takes no pad number)
    """
@typing.overload
def Hole(width: float, height: float) -> Panel:
    """
    as Hole, with a size of its own
    """
def graph(name: str, x: typing.Any, y: typing.Any, xerr: typing.Any = None, yerr: typing.Any = None) -> typing.Any:
    """
    A TGraphErrors through the points (x, y), with optional symmetric errors (one per point), like matplotlib's errorbar.
    """
def histo(name: str, values: typing.Any = None, bins: typing.Any = 100, range: typing.Any = None, weights: typing.Any = None, *, counts: typing.Any = None, edges: typing.Any = None, errors: typing.Any = None) -> typing.Any:
    """
    A TH1D filled with the values, like numpy.histogram: bins is a number (with the range taken from the values if not given, widened by 1% on each side) or the bin edges; with weights the errors come from the sum of the squared weights. Bins counted elsewhere are given as counts with their edges (one more than the counts, e.g. both from numpy.histogram) and optionally their errors, instead of values.
    """
def histo2d(name: str, x: typing.Any, y: typing.Any, bins: typing.Any = None, range: typing.Any = None, weights: typing.Any = None) -> typing.Any:
    """
    A TH2D filled with the pairs (x, y), like numpy.histogram2d (but 50 x 50 bins by default, a range from the values widened by 1%): bins is one number for both axes, (nx, ny) or (x edges, y edges), where a number and edges can be mixed; range is ((x0, x1), (y0, y1)); optional weights.
    """
def table(name: str, data: typing.Any, columns: typing.Any = None) -> typing.Any:
    """
    A tree with one branch per column of a dict of arrays, a numpy structured array or a pandas DataFrame, or of a 2D array (rows x columns) with the names in columns, to be used with Project1D, Filter, Define: numbers and bools keep their type, strings become std::string, other columns are skipped with a warning; missing numbers (masked or NA) are NaN.
    """
area: draw_option_t
area_smooth: draw_option_t
band: draw_option_t
band_smooth: draw_option_t
bars: draw_option_t
best_corner: box_placement_t
bin_numbers: range_unit_t
both_errors: ratio_errors_t
bottom_left: box_placement_t
bottom_right: box_placement_t
box: draw_option_t
boxes: draw_option_t
boxes_nomarkers: draw_option_t
brackets: draw_option_t
candle: draw_option_t
candle_mean: draw_option_t
candle_meanline: draw_option_t
candle_minmax: draw_option_t
candle_notched: draw_option_t
candle_points: draw_option_t
candle_scatter: draw_option_t
col: draw_option_t
col_clamped: draw_option_t
col_polar: draw_option_t
colz: draw_option_t
colz_clamped: draw_option_t
colz_polar: draw_option_t
colz_text: draw_option_t
cont: draw_option_t
cont_col: draw_option_t
cont_colz: draw_option_t
cont_fill: draw_option_t
cont_fillz: draw_option_t
cont_smooth: draw_option_t
cont_smoothz: draw_option_t
curve: draw_option_t
curve_clipped: draw_option_t
denom_errors: ratio_errors_t
frame_coordinates: coordinates_t
hbars: draw_option_t
hist: draw_option_t
hist_clipped: draw_option_t
hist_open: draw_option_t
hist_open_clipped: draw_option_t
iso: draw_option_t
kAlpine: int = 63
kAquamarine: int = 64
kArmy: int = 65
kAsh: int = 102
kAtlantic: int = 66
kAurora: int = 67
kAvocado: int = 68
kAzure: int = 860
kBeach: int = 69
kBird: int = 57
kBlack: int = 1
kBlackBody: int = 70
kBlue: int = 600
kBlueGreenYellow: int = 71
kBlueRedYellow: int = 60
kBlueYellow: int = 54
kBrown: int = 101
kBrownCyan: int = 72
kCMYK: int = 73
kCandy: int = 74
kCherry: int = 75
kCircle: int = 4
kCividis: int = 113
kCoffee: int = 76
kColorPrintableOnGrey: int = 62
kCool: int = 109
kCopper: int = 110
kCubehelix: int = 58
kCyan: int = 432
kDarkBodyRadiator: int = 53
kDarkRainBow: int = 77
kDarkRainbow: int = 77
kDarkTerrain: int = 78
kDashDotted: int = 4
kDashed: int = 2
kDeepSea: int = 51
kDot: int = 1
kDotted: int = 3
kFAlhambra: int = 3019
kFBricks: int = 3010
kFCircles: int = 3012
kFDashed1: int = 3017
kFDashed2: int = 3018
kFDiamonds: int = 3015
kFDotted1: int = 3001
kFDotted2: int = 3002
kFDotted3: int = 3003
kFEmpty: int = 0
kFFrieze: int = 3024
kFHatched1: int = 3004
kFHatched3: int = 3006
kFHatched4: int = 3007
kFMetopes: int = 3025
kFMondrian: int = 3014
kFPyramids: int = 3023
kFScales: int = 3009
kFSnowflakes: int = 3011
kFSolid: int = 1
kFStars1: int = 3021
kFStars2: int = 3022
kFTiles: int = 3013
kFWaves1: int = 3016
kFWaves2: int = 3020
kFWicker: int = 3008
kFall: int = 79
kFourSquaresPlus: int = 49
kFourSquaresX: int = 48
kFruitPunch: int = 80
kFuchsia: int = 81
kFullCircle: int = 20
kFullCross: int = 34
kFullCrossX: int = 47
kFullDiamond: int = 33
kFullDotLarge: int = 8
kFullDotMedium: int = 7
kFullDotSmall: int = 6
kFullDoubleDiamond: int = 43
kFullFourTrianglesPlus: int = 45
kFullFourTrianglesX: int = 41
kFullSquare: int = 21
kFullStar: int = 29
kFullThreeTriangles: int = 39
kFullTriangleDown: int = 23
kFullTriangleUp: int = 22
kGistEarth: int = 111
kGrape: int = 100
kGray: int = 920
kGreen: int = 416
kGreenBrownTerrain: int = 83
kGreenPink: int = 84
kGreenRedViolet: int = 59
kGreyScale: int = 52
kGreyYellow: int = 82
kHAlignCenter: int = 20
kHAlignLeft: int = 10
kHAlignRight: int = 30
kHatched2: int = 3005
kInvertedDarkBodyRadiator: int = 56
kIsland: int = 85
kLake: int = 86
kLightTemperature: int = 87
kLightTerrain: int = 88
kMagenta: int = 616
kMint: int = 89
kMultiply: int = 5
kNeon: int = 90
kOcean: int = 61
kOctagonCross: int = 38
kOpenCircle: int = 24
kOpenCross: int = 28
kOpenCrossX: int = 46
kOpenDiamond: int = 27
kOpenDiamondCross: int = 35
kOpenDoubleDiamond: int = 42
kOpenFourTrianglesPlus: int = 44
kOpenFourTrianglesX: int = 40
kOpenSquare: int = 25
kOpenSquareDiagonal: int = 36
kOpenStar: int = 30
kOpenThreeTriangles: int = 37
kOpenTriangleDown: int = 32
kOpenTriangleUp: int = 26
kOrange: int = 800
kP10Ash: int = 125
kP10Blue: int = 117
kP10Brown: int = 122
kP10Cyan: int = 126
kP10Gray: int = 120
kP10Green: int = 124
kP10Orange: int = 123
kP10Red: int = 119
kP10Violet: int = 121
kP10Yellow: int = 118
kP6Blue: int = 103
kP6Grape: int = 106
kP6Gray: int = 107
kP6Red: int = 105
kP6Violet: int = 108
kP6Yellow: int = 104
kP8Azure: int = 115
kP8Blue: int = 109
kP8Cyan: int = 114
kP8Gray: int = 116
kP8Green: int = 113
kP8Orange: int = 110
kP8Pink: int = 112
kP8Red: int = 111
kPastel: int = 91
kPearl: int = 92
kPigeon: int = 93
kPink: int = 900
kPlum: int = 94
kPlus: int = 2
kRainBow: int = 55
kRainbow: int = 55
kRed: int = 632
kRedBlue: int = 95
kRose: int = 96
kRust: int = 97
kSandyTerrain: int = 98
kSienna: int = 99
kSolar: int = 100
kSolid: int = 1
kSouthWest: int = 101
kSpring: int = 820
kStar: int = 3
kStarryNight: int = 102
kSunset: int = 103
kTeal: int = 840
kTemperatureMap: int = 104
kThermometer: int = 105
kUserFunctions: str = 'USER_FUNCTIONS'
kUserGraphs: str = 'USER_GRAPHS'
kVAlignBottom: int = 1
kVAlignCenter: int = 2
kVAlignTop: int = 3
kValentine: int = 106
kViolet: int = 880
kViridis: int = 112
kVisibleSpectrum: int = 107
kWaterMelon: int = 108
kWhite: int = 0
kYellow: int = 400
lego: draw_option_t
lego_col: draw_option_t
lego_col_polar: draw_option_t
lego_colz: draw_option_t
lego_noborders: draw_option_t
lego_polar: draw_option_t
line: draw_option_t
numer_errors: ratio_errors_t
pad_coordinates: coordinates_t
points: draw_option_t
points_arrows: draw_option_t
points_col: draw_option_t
points_colz: draw_option_t
points_endcaps: draw_option_t
points_line: draw_option_t
points_text: draw_option_t
points_xerr: draw_option_t
points_xerr_endcaps: draw_option_t
surf: draw_option_t
surf_col: draw_option_t
surf_col_polar: draw_option_t
surf_colz: draw_option_t
surf_contours: draw_option_t
surf_fill: draw_option_t
surf_fillz: draw_option_t
surf_polar: draw_option_t
surf_shaded: draw_option_t
text: draw_option_t
top_left: box_placement_t
top_right: box_placement_t
triangles: draw_option_t
triangles_col: draw_option_t
triangles_colz: draw_option_t
triangles_fill: draw_option_t
triangles_fillz: draw_option_t
triangles_wire: draw_option_t
user_coordinates: coordinates_t
violin: draw_option_t
violin_minmax: draw_option_t

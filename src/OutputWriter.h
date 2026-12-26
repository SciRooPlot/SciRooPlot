/*
 ******************************************************************************************
 * --------------------------------------- SciRooPlot -------------------------------------
 * Copyright (c) 2019-2026 Mario Krüger
 * Contact: mario.kruger@cern.ch
 * For a full list of contributors please see CONTRIBUTORS.md.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation in version 3 (or later) of the License.
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 * The GNU General Public License can be found here: <https://www.gnu.org/licenses/>.
 ******************************************************************************************
 */

#ifndef SRC_OUTPUTWRITER_H_
#define SRC_OUTPUTWRITER_H_

#include "SciRooPlot/PlotManager.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Validation.h"

class TAttFill;
class TCanvas;
class TF3;
class TLegend;
class TPad;
class TVirtualPad;

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * The output of PlotManager: the files of the modes written to the output directory, also those joining several plots (gif+, pdf+,
 * root+, data).
 */
//**************************************************************************************************
class PlotManager::OutputWriter
{
 public:
  OutputWriter(Impl& manager, std::string outputDirectory) : mManager(manager), mOutputDirectory(std::move(outputDirectory)) {}
  OutputWriter(const OutputWriter&) = delete;
  OutputWriter& operator=(const OutputWriter&) = delete;
  ~OutputWriter() { DropPartFile(); }

  // the functions of PlotManager (documented there)
  void SetOutputDirectory(const std::string& path);
  void SetDataRootFile(const std::string& fileName);
  void SetPictureFolder(const std::string& folder) { mPictureFolder = folder; }  // while MakePicture runs: where the file goes instead, unreported
  void ClearCanvasRegistry() { mCanvasRegistry.clear(); }

  const std::string& OutputDirectory() const { return mOutputDirectory; }  // as set, stored with the project
  const std::string& OutputFolder() const;                                 // where the files go: SCIROOPLOT_OUTDIR of the process, else the one set
  std::string InOutputFolder(const std::string& path) const;
  std::string HowToSetOutputDirectory() const;
  bool CreateOutputDirectory() const;
  static bool CreateFolder(const std::string& folderName);
  // a GeneratePlots call begins: no file written yet
  void Start() { mWrittenFiles.clear(); }
  void SetUpJoinedFile(const plot_mode_t& mode, const std::vector<Plot*>& selectedPlots);
  void WarnNonAsciiTexts(TVirtualPad* pad);
  static void KeepMarkersInPicture(TCanvas* canvas);
  static void SaveBitmap(TCanvas* canvas, const std::string& file);
  static std::shared_ptr<void> KeepCandleLines(TPad* pad);  // while the return value lives
  bool WriteOutput(Plot& fullPlot, const plot_mode_t& mode, const std::shared_ptr<TCanvas>& canvas, const std::map<uint8_t, std::string>& mapPalettes, const std::string& webAdaptation);
  // the end of a GeneratePlots call: the gif or pdf of several plots is closed (false if it could not be written), the plots or their
  // data written to the ROOT file of modes root+ and data
  bool CloseJoinedFile();
  bool SaveOutputFile(const plot_mode_t& mode, const std::vector<Plot*>& selectedPlots);
  // the file of the plot written last (key p reports it)
  const std::string& LastWrittenFile() const { return mLastWrittenFile; }
  void ForgetLastWrittenFile() { mLastWrittenFile.clear(); }
  // every file written since ForgetFilesOfRun, in the order written (the run report: also the files of later modes and joined files)
  const std::vector<std::string>& FilesOfRun() const { return mFilesOfRun; }
  void ForgetFilesOfRun() { mFilesOfRun.clear(); }

 private:
  Impl& mManager;
  bool SavePlotsToRootFile();
  std::string JoinedFile(const std::vector<std::string>& groups, const std::string& ending, std::string* commonGroup = nullptr) const;
  bool SaveDataToRootFile(const std::set<std::pair<std::string, std::string>>& keys);
  bool IsRootPath(const std::string& path) const;
  bool IsFreeOfInputs(const std::string& path) const;
  static bool CanWrite(const std::string& path);
  static bool ReplaceOutputFile(const std::string& tmpPath, const std::string& filePath, bool writeError);
  std::string StartPartFile(const std::string& file);
  void DropPartFile();
  bool AddGifFrame(Plot& fullPlot, const std::shared_ptr<TCanvas>& canvas);
  bool AddPdfPage(Plot& fullPlot, const std::shared_ptr<TCanvas>& canvas);
  std::string mDataRootFile{"Data.root"};
  std::string mJoinedFile;  // where the pages or frames of a joined file are written: a temporary file (mPartFile), or the file itself
  std::string mPartFile;
  std::map<std::string, std::shared_ptr<TCanvas>> mCanvasRegistry;
  template <typename writer_t>
  class OutlineWriter;
  class BitmapWriter;
  class PagesWriter;
  bool mWarnedOpaque{};                  // transparent fills in eps and ps files
  std::set<std::string> mNonAsciiTexts;  // reported once each (bitmap modes)
  // the animated gif of mode gif+: its file, the suffixes ROOT reads from the file name of a frame and of the one closing it, and the frame
  // painted last (written once the next one is painted, or at the end closing the gif, so a frame that fails cannot leave it unclosed)
  std::string mGifName;
  std::string mGifFrameSuffix;
  std::string mGifLastFrameSuffix;
  std::shared_ptr<TCanvas> mGifPendingFrame;
  // canvas size of the first frame of a gif (the size of the gif), and whether a frame of another size was reported (once per gif)
  std::optional<std::pair<uint32_t, uint32_t>> mGifSize;
  bool mGifSizeReported{};
  size_t mGifFrames{};
  // the pdf of mode pdf+, a page per plot: its file, the group its pages share (left out of their bookmarks), the number of pages and
  // the canvas of the last one (which closes the file)
  std::string mPdfName;
  std::string mPdfGroup;
  size_t mPdfPages{};
  std::shared_ptr<TCanvas> mPdfLastPage;
  std::map<std::string, std::string> mWrittenFiles;  // output file (lower case) -> group:name of the plot written to it, in the current GeneratePlots call
  std::string mLastWrittenFile;
  std::vector<std::string> mFilesOfRun;
  void NoteWritten(const std::string& path);
  static void ReserveColorIndices(TCanvas* canvas);
  static std::vector<TPad*> PadsOf(TPad* canvas);
  static std::vector<TAttFill*> FillsOf(TPad* canvas);
  // a fill pattern (style 3001 to 3025) in a svg file: its style, the colour it is written with and its own colour (#rrggbb)
  struct fill_pattern_t {
    int32_t style{};
    std::string mark;
    std::string color;
  };
  static std::shared_ptr<void> MarkFillPatterns(TPad* canvas, std::vector<fill_pattern_t>& patterns);  // while the return value lives
  static void RepairSvg(const std::string& path, const std::vector<fill_pattern_t>& patterns);
  static void PrepareMacro(TCanvas* canvas);
  static void RepairMacro(const std::string& path, TCanvas* canvas);
  static void WriteSamples(std::ostream& out, const TF3& function, const std::string& indent, const std::string& variable, const std::string& constructor);
  std::string mOutputDirectory;
  std::string mPictureFolder;
};

}  // end namespace SciRooPlot
#endif  // SRC_OUTPUTWRITER_H_

// The plot "trackingEfficiency" of the SciRooPlot example (detector/tracking), written as a plain ROOT macro
// (no SciRooPlot needed): an efficiency from two histograms, with binomial errors.
// Run it with:
//   root -l -b -q 'trackingEfficiency.C("<path to ExampleData>")'
void trackingEfficiency(const char* dataDir = "ExampleData", const char* output = "trackingEfficiency.pdf")
{
  gStyle->SetOptStat(0);
  gStyle->SetOptTitle(0);

  // read the inputs: reconstructed and generated tracks, in the TList "output" of the directory "TrackQA"
  TFile file(Form("%s/AnalysisResults_mc.root", dataDir));
  auto list = file.Get<TList>("TrackQA/output");
  auto rec = list ? static_cast<TH1*>(list->FindObject("hPt")) : nullptr;
  auto gen = list ? static_cast<TH1*>(list->FindObject("hPtGen")) : nullptr;
  if (!rec || !gen) {
    Error("trackingEfficiency", "TrackQA/output/hPt(Gen) not found in %s/AnalysisResults_mc.root", dataDir);
    return;
  }

  // binomial errors: the reconstructed tracks are a subset of the generated ones
  auto efficiency = static_cast<TH1*>(rec->Clone("efficiency"));
  efficiency->SetDirectory(nullptr);
  efficiency->Divide(rec, gen, 1.0, 1.0, "B");

  TCanvas canvas("canvas", "trackingEfficiency");
  canvas.SetCanvasSize(788, 788);
  canvas.SetMargin(0.15, 0.04, 0.15, 0.04);
  canvas.SetTicks(1, 1);
  canvas.SetLogx();
  canvas.SetGridy();
  for (auto axis : {efficiency->GetXaxis(), efficiency->GetYaxis()}) {
    axis->SetLabelFont(43);
    axis->SetLabelSize(31);
    axis->SetTitleFont(43);
    axis->SetTitleSize(39);
  }
  efficiency->GetXaxis()->SetRangeUser(0.1, 5.0);
  efficiency->GetXaxis()->SetNoExponent();
  efficiency->GetXaxis()->SetMoreLogLabels();
  efficiency->GetXaxis()->SetTitleOffset(1.0);
  efficiency->GetYaxis()->SetTitle("tracking efficiency");
  efficiency->GetYaxis()->SetTitleOffset(1.27);
  efficiency->SetMinimum(-0.05);
  efficiency->SetMaximum(1.0);
  efficiency->SetMarkerStyle(kFullCircle);
  efficiency->SetMarkerSize(1.4);
  efficiency->SetMarkerColor(kBlack);
  efficiency->SetLineColor(kBlack);
  efficiency->SetLineWidth(5);
  efficiency->Draw("AXIS");
  efficiency->Draw("AXIG SAME");
  efficiency->DrawCopy("E X0 SAME")->GetXaxis()->SetRangeUser(0.1, 3.0);  // the simulation runs out of tracks above
  canvas.SaveAs(output);
}

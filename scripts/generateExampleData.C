// Generates the pseudo-data of the example project (srp example-cpp / srp example-py).
// It runs at build time in <build>/share/scirooplot and is installed to ${SCIROOPLOT_DATA_DIR}/ExampleData.
// The random seed is fixed, so every build produces identical files.
//
// All numbers are made up, but shaped like what one meets in a real analysis:
//
//   higgs.root                        a Higgs "analysis": one directory per channel
//     diphoton/    mgg_data, mgg_signalMC, mgg_bkgFit (TF1), mgg_sigBkgFit (TF1)
//     fourLepton/  m4l_data, m4l_background, m4l_sigPlusBkg
//     limits/      expected, observed (TGraph), band1sigma, band2sigma (TGraphAsymmErrors)
//   spectra.root                      charged-particle spectra, data and simulation
//     data/        ptSpec, multDist, ptVsMult (TH2)
//     mc/          ptSpec, multDist
//     energyScan/  model_<sqrt(s)> (TF1, 12 energies), data_<sqrt(s)> (TGraphErrors, 5 of them), key (TH2: labelled cells)
//   AnalysisResults_data.root         typical grid-analysis output: a directory per task,
//   AnalysisResults_mc.root           each holding one TList called "output"
//     EventQA/output     hVtxZ, hEventSelection (labelled bins), hNPV (pile-up vertices)
//     TriggerQA/output   hLeadingPtAll, hLeadingPtTriggered
//     TrackQA/output     hEtaPhi, hPt, [mc only: hPtGen, hPtRecVsGen]
//     PIDQA/output       hTPCdEdxVsP, hTOFBetaVsP
//     CaloQA/output      hInvMassGG, hInvMassGGVsPt (TH2: mass vs. pair pT in six pT bins), hInvMassGGVsPtMixed (mixed events)
//   dimuon.root                       mMuMu: dimuon invariant mass from J/psi to the Z (raw counts, log bins)
//   jets/jets_R0{2,4,6}.root           jet spectra for three radii (a data source given as a directory)
//     hJetPt_R02 ... hJetPt_R06, [R04 only: fNLO_R04 (TF1), hJESResponse (TH2)]
//   heavyion.root                     Pb-Pb collisions
//     hV0M (centrality estimator), hPtEtaCent (THnSparse: pT, eta, centrality)
//     cent_0-10/, cent_10-30/, cent_30-50/   ptSpec (per event), v2 (TGraphErrors)
//     flow/        v2_{pi,K,p} (v2 vs. pT, 30-40%), v2ncq_{pi,K,p} (v2/n_q vs. KET/n_q), v2, v3, v4 (vs. centrality)
//     meanPt/      pp_{2.76,5,7,8,13}TeV, pPb_{5,8.16}TeV, XeXe_5.44TeV, PbPb_{2.76,5}TeV (TGraphErrors: mean pT vs. N_ch), <system>_syst
//     strangeness/ <hadron>_<system> (TGraphErrors: yield ratio to pions vs. multiplicity, 6 hadrons in 6 collision systems)
//     correlations/ ridge (TH2: pair yield vs. Delta phi, Delta eta; high multiplicity), ridge_lowMult, ridge_midMult (the same in lower
//                   multiplicity classes), fourier_longRange (TF1, V_2Delta in the title)
//     femtoscopy/  cf_{0-5,20-30,50-60} (TGraphErrors: pion correlation functions), fit_... (TF1, the radius in the title),
//                  photons_cf (TH1: photon pairs in central Pb-Pb), photons_fit (TF1, radius and lambda in the title)
//   tracks.root                       TTree "tracks": pt, eta, phi, charge, nClustersTPC, dcaXY, isPrimary
//   decays.root                       TTree "v0s": alpha, qT, pt (V0 candidates for an Armenteros-Podolanski plot)
//                                     TTree "d0ToK0sPiPi": m2KsPip, m2KsPim, m2PiPi (D0 -> K0S pi+ pi- for a Dalitz plot)
//   ml.root                           a classifier: score distributions hBDT_{sig,bkg}_{train,test} (same for DNN),
//                                     ROC curves roc_BDT, roc_DNN (TGraph, the AUC in the title), hFeatureImportance
//   medical.root                      ion beams in water and a treatment plan
//     depthDose/   proton_100MeV, proton_150MeV, proton_200MeV, carbon_280MeVu (dose vs. depth, % of the maximum)
//     plan/        doseMap (TH2: dose of a two-field proton plan in a transverse slice, % of the prescribed dose)
//   atomic.root                       collinear laser spectroscopy: hScan (counts vs. laser frequency offset over
//                                     the hyperfine structure of an isotope), fitScan (TF1, four Voigt lines)
//     strongField/ xenon_{1,2,4}e13 (photoelectron spectra with Freeman resonances), argon_1e14 (ATI plateau),
//                  TTree "vmi": px, pz (velocity-map image, atomic units), fitRing1, fitRing2 (TF1, angular distributions)
//     orbitals/    psi_2pz, psi_3pz, psi_3dz2, psi_3dxz (TH2: hydrogen orbitals in the x-z plane), radial_1s ... radial_3d (TF1)
//     photoeffect/ stoppingVoltage (TGraphErrors), fitStopping (TF1, h in the title), current_{365,436,546}nm,
//                  lead_photo, lead_compton, lead_pair, lead_total (TGraph: photon attenuation in lead)
//     laser/       probeOnly, withPump (TGraph: saturated absorption of Rb), rabi_{0,1,2}MHz (TGraphErrors), theory_{0,1,2}MHz (TF1)
//   accelerator.root                  a beam line: hBeamSpot (TH2: transverse beam profile at a screen),
//                                     TTree "beam": x, xp (horizontal phase space), rmsEllipse (TGraph, the emittance in the title)
//     lattice/     betaX, betaY (TGraph: beta functions along three FODO cells)
//   nuclear.root                      betaDecay/: tritium (spectrum), kurie (TGraphErrors), kurieFit (TF1, Q in the title),
//                                     endpoint_{0,05,1}eV (TF1: shape at the endpoint), cu64_betaMinus, cu64_betaPlus (TGraph)
//   neutrino.root                     reactor antineutrinos: survival (TGraphErrors vs. L/E), expectation (TGraph),
//                                     deltaChi2 (TH2: oscillation parameters), bestFit (TGraph, the values in the title)
//     crossSection/ qe, res, dis, total (TGraph: CC cross-section / E), data_{A,B,C} (TGraphErrors)
//   searches.root                     exclusion limits
//     darkMatter/  limit_{A,B,C} (TGraph), expected_A_{1,2}sigma (TGraphAsymmErrors), neutrinoFog (TGraphAsymmErrors)
//     stop/        upperLimit (TH2), observed, observed_theory{Up,Down}, expected, expected_{up,down} (TGraph contours)
//     dijet/       spectrum (TH1, log bins), fit (TF1, chi2/ndf in the title), significance (TH1), sigPlusBkg_{3,5}TeV (TGraph: fit
//                  plus an excited quark), significance_{3,5}TeV (TH1: the significance of that signal per bin)
//   astronomy.root                    rotation/ measured (TGraphErrors), bulge, disk, halo, total (TGraph: galaxy rotation curve)
//                                     sky/      gammaRays (TH2: the gamma-ray sky in galactic coordinates)
//                                     cmb/      measured (TGraphErrors), model (TGraph: CMB temperature power spectrum)
//   trigger.root                      muon trigger efficiencies: eta_2023, eta_2024 (TEfficiency), etaPhi_2023 (2D TEfficiency)
//   timeline.root                     TTree "diphoton": mass, lumi (diphoton candidates with the luminosity at which they came)
//   tpc.root                          TTree "clusters": x, y, z, t0 (clusters in the pad rows of a TPC, continuous readout, t0 in us)
//   clustering.root                   TTree "points": x, y, cluster (from a Gaussian mixture fit), clusterMap (TH2: cluster per cell),
//                                     ellipse_{1,2,3} (TGraph: 2 sigma of each fitted component), centres (TGraph)
//   mdn.root                          a mixture density network for the electron pT resolution (bremsstrahlung tail):
//                                     TTree "electrons": ptGen, deltaPt ((pT_rec - pT_gen) / pT_gen);
//                                     slice_component_{1,2,3,4}, slice_total (TGraph: at 2 < pT_gen < 2.5 GeV/c);
//                                     component_{1,2,3,4} (TGraphAsymmErrors: mean +- sigma vs. |eta|), weight_{1,2,3,4},
//                                     material (TGraph: radiation lengths vs. |eta|)
//   neutronstars.root                 neutron stars
//     structure/   eos_{soft,medium,stiff}, massRadius_{soft,medium,stiff} (TGraph), pulsar_J0740 (TGraphAsymmErrors),
//                  nicer_J0030, nicer_J0740 (TGraph ellipses)
//     merger/      strain, template (TGraph), spectrogram (TH2, log y bins), bolometric (TGraphErrors), model_{blue,red,total} (TF1)
//   biophysics.root                   TTree "dihedrals": phi, psi (Ramachandran plot); forceExtension (TGraphErrors), wormLikeChain
//                                     (TGraph: stretching DNA); fretEfficiency (TH1), fretFit, fretUnfolded, fretFolded (TF1);
//                                     rate_{noInhibitor,inhibitor} (TGraphErrors), fit_... (TF1, K_M in the title);
//                                     current (TGraph: ion channel), openDwellTimes (TH1, log bins), fit_openDwellTimes (TF1)
//   theory.root                       alphaS (TGraphAsymmErrors band), alphaS_measurements; pdf_{uv,dv,g,sea} (bands);
//                                     lattice_{3p,energy,entropy} (bands), crossover; bifurcation (TH2F), lyapunov (TGraph);
//                                     binder_L{8,16,32,64}, magnetisation_L{8,16,32,64} (TGraphErrors), onsager (TF1)
//   electronics.root                  a hybrid pixel chip, its analogue front end and its data link
//     pixelChip/   scan_{A,B,C} (TGraphAsymmErrors: threshold scans, threshold and noise in the title), fit_{A,B,C} (TF1),
//                  TTree "pixels": col, row, thresholdUntuned, threshold, noise, trim, masked (128 x 64 pixels before and
//                  after tuning), fitTuned (TF1, sigma in the title)
//     frontEnd/    pulse_{2,5,10}ke (TGraph: shaper output), gain_{25,100}ns, phase_{25,100}ns (TGraph: frequency response),
//                  gainModel_..., phaseModel_... (TGraph: ideal CR-RC^2 shaper)
//     link/        eye_{1..10}m (TH2F: eye diagrams of a 2.56 Gb/s link after 1 to 10 m of cable)
//     antenna/     broadside, steered30 (TGraphPolar: radiation patterns of a patch array), ..._model (TGraphPolar)
//   climate.root                      warmingMap (TH2: warming 2015-2024 vs. 1951-1980), lightningEurope (TH2Poly)
//   detector.root                     calo/cellStatus (TH2: good, dead and bad cells), conversions/vertexXY (TH2: photon conversion
//                                     vertices), v0/{cowboy,sailor}_{pos,neg} (TGraph: the daughter tracks of a V0 decay),
//                                     pid/{tracked,matched,identified} (TGraphAsymmErrors: pion efficiencies vs. pT)
//   qcd.root                          final results of a pp analysis, each with statistical (_stat) and systematic (_syst) uncertainties
//     correlations/ pp, dp, dp_lowPt, dp_highPt (_stat, _syst: TGraphErrors, correlation functions vs. Delta phi)
//     neutralMesons/ pi0 (_stat, _syst), pi0_fit (TF1), nlo_{A,B,C} (TGraphAsymmErrors: scale bands), generator_{A,B,C} (TGraph);
//                   etaToPi0_jetPt{10,20,40,60} (_stat, _syst: eta/pi0 vs. z in jets), generator_jetPt{10,20,40,60} (TGraph)
//     fragmentation/ {g,u,d,s,c}_{LO,NLO,NNLO} (TGraphAsymmErrors: z D(z) bands), {g,u,d,s,c}_{LO,NLO}_central (TGraph)
//   co2.csv                           monthly atmospheric CO2: year (decimal), co2, deseasonalized
//   stars.csv                         a star catalogue for a Hertzsprung-Russell diagram: bv (colour index), logL
//   spikes.csv                        spike times of a neuron in 40 trials around a stimulus: trial, time (ms)
//   temperature.csv                   global temperature anomaly per year: year, anomaly, smoothed (11-year running mean)
//   warming.csv                       temperature anomaly per year and 5-degree latitude band: year, latitude, anomaly
//   membrane.csv                      Hodgkin-Huxley action potentials: time (ms), voltage (mV), current (uA/cm^2)
//   tuning.csv                        orientation tuning of a visual cortex neuron: orientation (deg), rate, rate_err
//   ptSpec_published.csv              "HEPData" table: pt, pt_err, value, stat, syst
//   testbeam.csv                      calorimeter test beam: energy, resolution, resolution_err
//   luminosity.csv                    integrated luminosity per week: time (unix), lumi
//   raa_published.csv                 nuclear modification factor 0-10%: pt, pt_err, raa, stat, syst_low, syst_high
//   runQA.csv                         run-by-run QA: run, meanNch, meanNch_err
//   systematics.csv                   relative systematic uncertainties vs. pT per source
//   logo.png                          the logo of the invented example experiment (for Pad::AddImage)

#include <Math/ProbFuncMathCore.h>
#include <TCanvas.h>
#include <TEfficiency.h>
#include <TEllipse.h>
#include <TError.h>
#include <TF1.h>
#include <TFile.h>
#include <TFitResult.h>
#include <TGenPhaseSpace.h>
#include <TGraph.h>
#include <TGraphErrors.h>
#include <TGraphAsymmErrors.h>
#include <TGraphPolar.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TH2Poly.h>
#include <TLatex.h>
#include <TLorentzVector.h>
#include <THnSparse.h>
#include <TList.h>
#include <TMath.h>
#include <TROOT.h>
#include <TRandom3.h>
#include <TSpline.h>
#include <TSystem.h>
#include <TTree.h>
#include <TVector2.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <functional>
#include <fstream>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace
{
const std::string kFolder = "ExampleData/";

// --------------------------------------------------------------------------------------------------
// shared physics models
// --------------------------------------------------------------------------------------------------

// charged-particle pT spectrum: two-component model (exponential + power law), times pT
std::unique_ptr<TF1> PtSpectrumFunc(const char* name, double powerN)
{
  auto tcm = [](double* x, double* par) {
    const double pT = x[0];
    const double m = 0.13957039;  // pion mass
    const double y = par[0] * std::exp(-(std::sqrt(pT * pT + m * m) - m) / par[1]) + par[2] / std::pow(1 + (pT * pT) / (par[3] * par[3] * par[4]), par[4]);
    return pT * y;
  };
  auto func = std::make_unique<TF1>(name, tcm, 0.1, 20., 5);
  func->SetParameters(95.31849945, 0.16398725, 6.60023282, 0.74124785, powerN);
  func->SetNpx(2000);
  return func;
}

// charged-particle multiplicity: sum of two negative binomial distributions
std::unique_ptr<TF1> MultiplicityFunc(const char* name, double meanSemihard)
{
  auto doubleNBD = [](double* x, double* par) {
    auto NBD = [](double n, double mean, double k) {
      return TMath::Gamma(n + k) / (TMath::Gamma(n + 1) * TMath::Gamma(k)) * std::pow(mean / (k + mean), n) / std::pow(1.0 + mean / k, k);
    };
    return par[0] * NBD(x[0], par[1], par[2]) + (1 - par[0]) * NBD(x[0], par[3], par[4]);
  };
  auto func = std::make_unique<TF1>(name, doubleNBD, 0., 100., 5);
  func->SetParameters(0.59482043, 4.51789303, 1.62701245, meanSemihard, 3.20841373);
  func->SetNpx(1000);
  return func;
}

// mean energy loss in the TPC (ALEPH parameterisation, in units of the minimum-ionising signal ~ 50)
double TPCdEdx(double p, double mass)
{
  const double bg = p / mass;
  const double beta = bg / std::sqrt(1. + bg * bg);
  const double kp1 = 0.76176e-1, kp2 = 10.632, kp3 = 0.13279e-4, kp4 = 1.8631, kp5 = 1.9479;
  const double aa = std::pow(beta, kp4);
  const double bb = std::log(kp3 + std::pow(1. / bg, kp5));
  return 50. * kp1 * (kp2 - aa - bb) / aa;
}

struct Species {
  const char* name;
  double mass;
  double abundance;
};
const std::vector<Species> kSpecies = {{"e", 0.000511, 0.02}, {"pi", 0.13957, 0.80}, {"K", 0.49368, 0.12}, {"p", 0.93827, 0.06}};

const Species& RandomSpecies()
{
  double r = gRandom->Rndm();
  for (const auto& species : kSpecies) {
    if (r < species.abundance) return species;
    r -= species.abundance;
  }
  return kSpecies[1];
}

std::vector<double> LogBins(int nBins, double min, double max)
{
  std::vector<double> edges;
  for (int i = 0; i <= nBins; ++i) edges.push_back(min * std::pow(max / min, static_cast<double>(i) / nBins));
  return edges;
}

const std::vector<double> kPtBins = {0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.45, 0.5, 0.55, 0.6, 0.65, 0.7, 0.75,
                                     0.8, 0.85, 0.9, 0.95, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9,
                                     2.0, 2.2, 2.4, 2.6, 2.8, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 4.5, 5.0, 5.5,
                                     6.0, 6.5, 7.0, 8.0, 9.0, 10.0, 11., 12., 13., 14., 15., 16., 18., 20.};

// --------------------------------------------------------------------------------------------------
// higgs.root
// --------------------------------------------------------------------------------------------------
void WriteHiggs()
{
  TFile file((kFolder + "higgs.root").data(), "RECREATE");

  {  // H -> gamma gamma: smoothly falling background with a small peak at 125 GeV
    file.mkdir("diphoton")->cd();
    const double mH = 125.1, width = 1.7, nSignal = 700.;
    TF1 truth("truth", "[0]*exp(-(x-100.)/[1]) + [2]*TMath::Gaus(x,[3],[4],true)", 100., 160.);
    truth.SetParameters(4200., 32., nSignal, mH, width);

    auto* data = new TH1D("mgg_data", "", 60, 100., 160.);
    data->GetXaxis()->SetTitle("#it{m}_{#gamma#gamma} (GeV)");
    data->GetYaxis()->SetTitle("events / GeV");
    for (int i = 1; i <= data->GetNbinsX(); ++i) {
      const double expected = truth.Integral(data->GetBinLowEdge(i), data->GetBinLowEdge(i + 1));
      const double observed = gRandom->Poisson(expected);
      data->SetBinContent(i, observed);
      data->SetBinError(i, std::sqrt(observed));
    }
    data->Write();

    auto* signalMC = new TH1D("mgg_signalMC", "", 120, 115., 135.);
    signalMC->GetXaxis()->SetTitle("#it{m}_{#gamma#gamma} (GeV)");
    signalMC->GetYaxis()->SetTitle("events / 0.17 GeV");
    signalMC->Sumw2();
    for (int i = 0; i < 50000; ++i) {
      // core resolution plus a low-mass tail from photon conversions
      signalMC->Fill((gRandom->Rndm() < 0.85) ? gRandom->Gaus(mH, width) : mH - std::abs(gRandom->Gaus(0., 3. * width)));
    }
    signalMC->Write();

    TF1 bkgFit("mgg_bkgFit", "[0]*exp(-(x-100.)/[1])", 100., 160.);
    bkgFit.SetParameters(4000., 30.);
    data->Fit(&bkgFit, "Q0N");
    bkgFit.Write();
    TF1 sigBkgFit("mgg_sigBkgFit", "[0]*exp(-(x-100.)/[1]) + [2]*TMath::Gaus(x,[3],[4],true)", 100., 160.);
    sigBkgFit.SetParameters(bkgFit.GetParameter(0), bkgFit.GetParameter(1), 500., mH, width);
    sigBkgFit.FixParameter(4, width);
    data->Fit(&sigBkgFit, "Q0N");
    sigBkgFit.SetNpx(1000);
    sigBkgFit.Write();
  }
  {  // H -> ZZ* -> 4 leptons: Z -> 4l peak, ZZ continuum, reducible background, Higgs peak
    file.mkdir("fourLepton")->cd();
    TF1 background("background", "[0]*TMath::Gaus(x,91.2,2.2,true) + [1]*(1+TMath::Erf((x-150.)/25.)) + [2]*exp(-(x-80.)/40.)", 70., 170.);
    background.SetParameters(95., 2.2, 1.6);
    TF1 signal("signal", "[0]*TMath::Gaus(x,125.1,1.8,true)", 70., 170.);
    signal.SetParameter(0, 38.);

    auto* data = new TH1D("m4l_data", "", 40, 70., 170.);
    auto* bkg = new TH1D("m4l_background", "", 40, 70., 170.);
    auto* sigPlusBkg = new TH1D("m4l_sigPlusBkg", "", 40, 70., 170.);
    for (auto* hist : {data, bkg, sigPlusBkg}) {
      hist->GetXaxis()->SetTitle("#it{m}_{4l} (GeV)");
      hist->GetYaxis()->SetTitle("events / 2.5 GeV");
    }
    for (int i = 1; i <= data->GetNbinsX(); ++i) {
      const double lo = data->GetBinLowEdge(i), hi = data->GetBinLowEdge(i + 1);
      const double b = background.Integral(lo, hi) / 2.5;
      const double s = signal.Integral(lo, hi) / 2.5;
      bkg->SetBinContent(i, b);
      sigPlusBkg->SetBinContent(i, b + s);
      const double observed = gRandom->Poisson(b + s);
      data->SetBinContent(i, observed);
      data->SetBinError(i, std::sqrt(observed));
    }
    data->Write();
    bkg->Write();
    sigPlusBkg->Write();
  }
  {  // 95% CL upper limits on the signal strength vs. Higgs-boson mass, with an excess near 125 GeV
    file.mkdir("limits")->cd();
    const int n = 41;
    TGraph expected(n), observed(n);
    TGraphAsymmErrors band1(n), band2(n);
    for (int i = 0; i < n; ++i) {
      const double m = 110. + i;
      const double median = 0.25 + 0.3 * std::pow((m - 110.) / 40. - 0.45, 2) + 0.12 * std::exp(-std::pow((m - 145.) / 6., 2));
      const double excess = 1.6 * std::exp(-0.5 * std::pow((m - 125.1) / 2.5, 2));
      expected.SetPoint(i, m, median);
      observed.SetPoint(i, m, median * (1. + 0.15 * gRandom->Gaus()) + excess);
      band1.SetPoint(i, m, median);
      band1.SetPointError(i, 0., 0., 0.28 * median, 0.39 * median);
      band2.SetPoint(i, m, median);
      band2.SetPointError(i, 0., 0., 0.47 * median, 0.86 * median);
    }
    for (auto* graph : std::vector<TGraph*>{&expected, &observed, &band1, &band2}) {
      graph->GetXaxis()->SetTitle("#it{m}_{H} (GeV)");
      graph->GetYaxis()->SetTitle("95% CL limit on #sigma/#sigma_{SM}");
    }
    expected.Write("expected");
    observed.Write("observed");
    band1.Write("band1sigma");
    band2.Write("band2sigma");
  }
}

// --------------------------------------------------------------------------------------------------
// spectra.root
// --------------------------------------------------------------------------------------------------
TH1D* PtSpectrum(const char* name, TF1& func, int nTracks, double nEvents)
{
  auto* hist = new TH1D(name, "", kPtBins.size() - 1, kPtBins.data());
  hist->Sumw2();
  hist->FillRandom(func.GetName(), nTracks);
  hist->Scale(1. / nEvents, "width");
  hist->GetXaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
  hist->GetYaxis()->SetTitle("1/#it{N}_{ev} d#it{N}/d#it{p}_{T} (GeV/#it{c})^{-1}");
  return hist;
}

TH1D* MultDist(const char* name, TF1& func, int nEvents)
{
  auto* hist = new TH1D(name, "", 71, -0.5, 70.5);
  hist->Sumw2();
  hist->FillRandom(func.GetName(), nEvents);
  hist->Scale(1. / nEvents);
  hist->GetXaxis()->SetTitle("#it{N}_{ch}");
  hist->GetYaxis()->SetTitle("#it{P}(#it{N}_{ch})");
  return hist;
}

void WriteSpectra(TF1& ptData, TF1& ptMC, TF1& multData, TF1& multMC)
{
  const int nEvents = 100000;
  const int nTracks = 300000;
  TFile file((kFolder + "spectra.root").data(), "RECREATE");

  file.mkdir("data")->cd();
  PtSpectrum("ptSpec", ptData, nTracks, nEvents)->Write();
  MultDist("multDist", multData, nEvents)->Write();
  // mean pT rises with multiplicity
  auto* ptVsMult = new TH2D("ptVsMult", "", 60, 0.5, 60.5, 50, 0., 5.);
  ptVsMult->GetXaxis()->SetTitle("#it{N}_{ch}");
  ptVsMult->GetYaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
  ptVsMult->GetZaxis()->SetTitle("tracks");
  for (int i = 0; i < nTracks; ++i) {
    const double nch = multData.GetRandom(1., 60.);
    const double meanPt = 0.4 + 0.006 * nch;
    // Gamma(k = 2) distributed pT with mean meanPt
    ptVsMult->Fill(nch, gRandom->Exp(meanPt / 2.) + gRandom->Exp(meanPt / 2.));
  }
  ptVsMult->Write();

  // the simulation has ten times more events, stored per event like the data
  file.mkdir("mc")->cd();
  PtSpectrum("ptSpec", ptMC, 10 * nTracks, 10 * nEvents)->Write();
  MultDist("multDist", multMC, 10 * nEvents)->Write();
}

// --------------------------------------------------------------------------------------------------
// AnalysisResults_{data,mc}.root
// --------------------------------------------------------------------------------------------------
void WriteAnalysisResults(bool isMC, TF1& ptFunc)
{
  const int nEvents = isMC ? 400000 : 1000000;
  const int nTracks = 200000;
  TFile file((kFolder + (isMC ? "AnalysisResults_mc.root" : "AnalysisResults_data.root")).data(), "RECREATE");
  auto writeTask = [&](const char* task, TList& output) {
    file.mkdir(task)->cd();
    output.Write("output", TObject::kSingleKey);
  };

  {  // event QA: vertex position and the event selection
    TList output;
    output.SetOwner();
    auto* vtxZ = new TH1D("hVtxZ", "", 120, -30., 30.);
    vtxZ->GetXaxis()->SetTitle("#it{z}_{vtx} (cm)");
    vtxZ->GetYaxis()->SetTitle("events");
    const std::vector<const char*> steps = {"all", "triggered", "vertex found", "|#it{z}_{vtx}| < 10 cm", "no pile-up"};
    auto* selection = new TH1D("hEventSelection", "", steps.size(), 0., steps.size());
    for (size_t i = 0; i < steps.size(); ++i) selection->GetXaxis()->SetBinLabel(i + 1, steps[i]);
    selection->GetYaxis()->SetTitle("events");
    const double vtxMean = isMC ? 0. : 0.4, vtxSigma = isMC ? 6.0 : 6.6;
    for (int i = 0; i < nEvents; ++i) {
      selection->Fill(0.5);
      if (gRandom->Rndm() > 0.86) continue;
      selection->Fill(1.5);
      if (gRandom->Rndm() > 0.96) continue;
      selection->Fill(2.5);
      const double z = gRandom->Gaus(vtxMean, vtxSigma);
      vtxZ->Fill(z);
      if (std::abs(z) > 10.) continue;
      selection->Fill(3.5);
      if (gRandom->Rndm() < (isMC ? 0.005 : 0.02)) continue;
      selection->Fill(4.5);
    }
    // number of reconstructed pile-up vertices; the tail reaches beyond the histogram range
    auto* nPV = new TH1D("hNPV", "", 60, -0.5, 59.5);
    nPV->GetXaxis()->SetTitle("#it{N}_{PV}");
    nPV->GetYaxis()->SetTitle("events");
    for (int i = 0; i < nEvents / 10; ++i) nPV->Fill(gRandom->Poisson(isMC ? 30. : 34.) + ((gRandom->Rndm() < 0.03) ? gRandom->Exp(25.) : 0.));
    output.Add(vtxZ);
    output.Add(selection);
    output.Add(nPV);
    writeTask("EventQA", output);
  }
  {  // trigger: leading-track pT of all events and of events accepted by a high-pT trigger (threshold ~8 GeV)
    TList output;
    output.SetOwner();
    auto* all = new TH1D("hLeadingPtAll", "", 40, 0., 20.);
    all->GetXaxis()->SetTitle("leading track #it{p}_{T} (GeV/#it{c})");
    all->GetYaxis()->SetTitle("events");
    auto* triggered = static_cast<TH1D*>(all->Clone("hLeadingPtTriggered"));
    for (int i = 0; i < nEvents / 5; ++i) {
      const double pt = gRandom->Uniform(0., 20.);
      all->Fill(pt);
      if (gRandom->Rndm() < 0.98 * 0.5 * (1. + TMath::Erf((pt - 8.) / (std::sqrt(2.) * 1.5)))) triggered->Fill(pt);
    }
    output.Add(all);
    output.Add(triggered);
    writeTask("TriggerQA", output);
  }
  {  // track QA: acceptance and pT, for simulation also the generated tracks and the pT response
    TList output;
    output.SetOwner();
    auto* etaPhi = new TH2D("hEtaPhi", "", 36, -0.9, 0.9, 72, 0., 2. * TMath::Pi());
    etaPhi->GetXaxis()->SetTitle("#eta");
    etaPhi->GetYaxis()->SetTitle("#varphi (rad)");
    etaPhi->GetZaxis()->SetTitle("tracks");
    auto* pt = new TH1D("hPt", "", kPtBins.size() - 1, kPtBins.data());
    pt->GetXaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
    pt->GetYaxis()->SetTitle("reconstructed tracks");
    auto* ptGen = static_cast<TH1D*>(pt->Clone("hPtGen"));
    ptGen->GetYaxis()->SetTitle("generated particles");
    auto* response = new TH2D("hPtRecVsGen", "", 50, 0., 10., 50, 0., 10.);
    response->GetXaxis()->SetTitle("#it{p}_{T}^{gen} (GeV/#it{c})");
    response->GetYaxis()->SetTitle("#it{p}_{T}^{rec} (GeV/#it{c})");
    for (int i = 0; i < nTracks; ++i) {
      const double ptTrue = ptFunc.GetRandom();
      const double eta = gRandom->Uniform(-0.9, 0.9);
      const double phi = gRandom->Uniform(0., 2. * TMath::Pi());
      ptGen->Fill(ptTrue);
      // tracking efficiency rises steeply at low pT; one TPC sector (of 18) is switched off in data
      const double sector = std::floor(phi / (2. * TMath::Pi() / 18.));
      const double efficiency = 0.82 * (1. - std::exp(-(ptTrue - 0.1) / 0.18)) * ((!isMC && sector == 5.) ? 0. : 1.);
      if (gRandom->Rndm() > efficiency) continue;
      // relative pT resolution grows linearly with pT
      const double ptRec = ptTrue * (1. + gRandom->Gaus(0., 0.01 + 0.004 * ptTrue));
      etaPhi->Fill(eta, phi);
      pt->Fill(ptRec);
      response->Fill(ptTrue, ptRec);
    }
    output.Add(etaPhi);
    output.Add(pt);
    if (isMC) {
      output.Add(ptGen);
      output.Add(response);
    } else {
      delete ptGen;
      delete response;
    }
    writeTask("TrackQA", output);
  }
  {  // particle identification: TPC energy loss and TOF velocity vs. momentum
    TList output;
    output.SetOwner();
    const auto pBins = LogBins(150, 0.15, 10.);
    auto* dEdx = new TH2D("hTPCdEdxVsP", "", pBins.size() - 1, pBins.data(), 200, 20., 220.);
    dEdx->GetXaxis()->SetTitle("#it{p} (GeV/#it{c})");
    dEdx->GetYaxis()->SetTitle("TPC d#it{E}/d#it{x} (arb. units)");
    dEdx->GetZaxis()->SetTitle("tracks");
    auto* beta = new TH2D("hTOFBetaVsP", "", pBins.size() - 1, pBins.data(), 200, 0.3, 1.1);
    beta->GetXaxis()->SetTitle("#it{p} (GeV/#it{c})");
    beta->GetYaxis()->SetTitle("TOF #beta");
    beta->GetZaxis()->SetTitle("tracks");
    for (int i = 0; i < 2 * nTracks; ++i) {
      const auto& species = RandomSpecies();
      const double p = ptFunc.GetRandom(0.15, 10.) * 1.1;
      dEdx->Fill(p, TPCdEdx(p, species.mass) * (1. + gRandom->Gaus(0., 0.06)));
      // 3.7 m flight path, 80 ps time resolution
      const double b = p / std::sqrt(p * p + species.mass * species.mass);
      const double tof = 3.7 / (b * 0.299792458) + gRandom->Gaus(0., 0.08);
      if (p > 0.3) beta->Fill(p, 3.7 / (tof * 0.299792458));
    }
    output.Add(dEdx);
    output.Add(beta);
    writeTask("PIDQA", output);
  }
  {  // calorimeter: two-photon invariant mass with pi0 and eta peaks on a combinatorial background
    TList output;
    output.SetOwner();
    auto* invMass = new TH1D("hInvMassGG", "", 160, 0., 0.8);
    invMass->GetXaxis()->SetTitle("#it{m}_{#gamma#gamma} (GeV/#it{c}^{2})");
    invMass->GetYaxis()->SetTitle("pairs");
    TF1 background("combinatorial", "x*exp(-x/0.12)", 0., 0.8);
    for (int i = 0; i < 400000; ++i) invMass->Fill(background.GetRandom());
    const double resolution = isMC ? 0.010 : 0.012;
    for (int i = 0; i < 40000; ++i) invMass->Fill(gRandom->Gaus(0.135, resolution));
    for (int i = 0; i < 10000; ++i) invMass->Fill(gRandom->Gaus(0.548, 2.5 * resolution));
    output.Add(invMass);
    // the same pairs in bins of their pT: at high pT there are fewer pi0, but the peak gets narrower and stands out a bit more; it moves up with the
    // calorimeter non-linearity (stronger in data); an own random generator keeps all other example data unchanged
    TRandom3 random(isMC ? 7 : 8);
    const std::vector<double> pairPtBins = {1., 1.5, 2., 3., 4., 6., 10.};
    auto* invMassVsPt = new TH2D("hInvMassGGVsPt", "", 120, 0., 0.3, pairPtBins.size() - 1, pairPtBins.data());
    invMassVsPt->GetXaxis()->SetTitle("#it{m}_{#gamma#gamma} (GeV/#it{c}^{2})");
    invMassVsPt->GetYaxis()->SetTitle("pair #it{p}_{T} (GeV/#it{c})");
    invMassVsPt->GetZaxis()->SetTitle("pairs");
    // combinatorial background m exp(-m / T) (a sum of two exponentials): falls steeply with pT, its maximum moves up with pT
    auto combinatorial = [&random](double& mass, double& pairPt) {
      pairPt = 1. + random.Exp(0.9);
      mass = (0.035 + 0.02 * pairPt) * (random.Exp(1.) + random.Exp(1.));
    };
    double mass{}, pairPt{};
    for (int i = 0; i < 1500000; ++i) {
      combinatorial(mass, pairPt);
      invMassVsPt->Fill(mass, pairPt);
    }
    for (int i = 0; i < 300000; ++i) {  // pi0: falls with pT a little slower than the background, resolution improving with pT
      pairPt = 1. + random.Exp(1.05);
      const double width = (isMC ? 0.0085 : 0.010) * (0.6 + 0.5 / std::sqrt(pairPt));
      const double peak = 0.135 * (1. + (isMC ? 0.002 : 0.006) * std::log(pairPt));
      invMassVsPt->Fill(random.Gaus(peak, width), pairPt);
    }
    output.Add(invMassVsPt);
    // the background estimate from event mixing (photons of different events): the combinatorial shape only, with more pairs
    auto* invMassVsPtMixed = static_cast<TH2D*>(invMassVsPt->Clone("hInvMassGGVsPtMixed"));
    invMassVsPtMixed->Reset();
    for (int i = 0; i < 6000000; ++i) {
      combinatorial(mass, pairPt);
      invMassVsPtMixed->Fill(mass, pairPt);
    }
    output.Add(invMassVsPtMixed);
    writeTask("CaloQA", output);
  }
}

// --------------------------------------------------------------------------------------------------
// tracks.root
// --------------------------------------------------------------------------------------------------
void WriteTracks(TF1& ptFunc)
{
  TFile file((kFolder + "tracks.root").data(), "RECREATE");
  TTree tree("tracks", "reconstructed tracks");
  float pt{}, eta{}, phi{}, dcaXY{};
  int charge{}, nClustersTPC{};
  bool isPrimary{};
  tree.Branch("pt", &pt);
  tree.Branch("eta", &eta);
  tree.Branch("phi", &phi);
  tree.Branch("charge", &charge);
  tree.Branch("nClustersTPC", &nClustersTPC);
  tree.Branch("dcaXY", &dcaXY);
  tree.Branch("isPrimary", &isPrimary);
  for (int i = 0; i < 40000; ++i) {
    pt = ptFunc.GetRandom();
    eta = gRandom->Uniform(-0.9, 0.9);
    phi = gRandom->Uniform(0., 2. * TMath::Pi());
    charge = (gRandom->Rndm() < 0.5) ? -1 : 1;
    // tracks at large |eta| leave the TPC early and have fewer clusters
    nClustersTPC = std::min(159, static_cast<int>(gRandom->Gaus(150. - 40. * std::pow(std::abs(eta), 3), 8.)));
    // secondaries (weak decays, material) have a wide distance-of-closest-approach distribution
    isPrimary = gRandom->Rndm() < 0.9;
    const double dcaResolution = 0.002 + 0.003 / pt;  // cm
    dcaXY = isPrimary ? gRandom->Gaus(0., dcaResolution) : gRandom->Gaus(0., 0.3) * gRandom->Exp(1.);
    tree.Fill();
  }
  tree.Write();
}

// --------------------------------------------------------------------------------------------------
// csv tables
// --------------------------------------------------------------------------------------------------
void WriteTables(TF1& ptData)
{
  {  // a published measurement in HEPData style, with statistical and systematic uncertainties
    const double norm = 300000. / (ptData.Integral(0.1, 20.) * 100000.);
    std::ofstream table(kFolder + "ptSpec_published.csv");
    table << "pt,pt_err,value,stat,syst\n";
    for (double pt : {0.15, 0.25, 0.35, 0.5, 0.7, 0.9, 1.25, 1.75, 2.5, 3.5, 5.0, 7.0, 10.0, 14.0}) {
      const double value = norm * ptData.Eval(pt) * (1. + gRandom->Gaus(0., 0.02));
      table << pt << ",0," << value << "," << 0.01 * value * (1. + pt / 4.) << "," << 0.06 * value << "\n";
    }
  }
  {  // calorimeter test beam: sigma_E / E = 10%/sqrt(E) (+) 1% (+) 5%/E
    std::ofstream table(kFolder + "testbeam.csv");
    table << "energy,resolution,resolution_err\n";
    for (double energy : {0.5, 1., 2., 3., 5., 8., 10., 15., 20., 30., 50., 80., 100.}) {
      const double resolution = std::sqrt(std::pow(0.10 / std::sqrt(energy), 2) + std::pow(0.01, 2) + std::pow(0.05 / energy, 2));
      table << energy << "," << resolution * (1. + gRandom->Gaus(0., 0.02)) << "," << 0.02 * resolution << "\n";
    }
  }
  {  // integrated luminosity delivered per week of a data-taking year (unix time)
    std::ofstream table(kFolder + "luminosity.csv");
    table << "time,lumi\n";
    const double start = 1680307200.;  // 2023-04-01
    double lumi = 0.;
    for (int week = 0; week < 30; ++week) {
      const double ramp = std::min(1., week / 8.);           // intensity ramp-up
      const bool technicalStop = (week == 12 || week == 13);  // no beam
      if (!technicalStop) lumi += ramp * gRandom->Uniform(1.2, 1.8);
      table << static_cast<long>(start + week * 7 * 86400) << "," << lumi << "\n";
    }
  }
  {  // a published nuclear modification factor, 0-10%, with asymmetric systematic uncertainties
    std::ofstream table(kFolder + "raa_published.csv");
    table << "pt,pt_err,raa,stat,syst_low,syst_high\n";
    for (double pt : {0.6, 1.0, 1.5, 2.5, 3.5, 5.0, 7.0, 9.0, 12.0, 16.0}) {
      const double supp = 0.85 * std::exp(-std::pow(std::log(pt / 7.) / 1.6, 2));
      const double raa = ((1. - supp) * (1. - std::exp(-pt / 1.2)) + 0.25 * std::exp(-pt / 1.2)) * (1. + gRandom->Gaus(0., 0.03));
      table << pt << "," << 0.1 * pt << "," << raa << "," << 0.02 * raa << "," << 0.08 * raa << "," << 0.12 * raa << "\n";
    }
  }
  {  // run-by-run QA: mean multiplicity per run, two runs with a detector problem
    std::ofstream table(kFolder + "runQA.csv");
    table << "run,meanNch,meanNch_err\n";
    int run = 544013;
    for (int i = 0; i < 60; ++i) {
      run += 1 + static_cast<int>(gRandom->Exp(6.));
      double mean = 9.6 * (1. + gRandom->Gaus(0., 0.004));
      if (i == 17 || i == 42) mean *= 0.93;  // TPC sector off
      table << run << "," << mean << "," << 0.02 << "\n";
    }
  }
  {  // relative systematic uncertainties of the pT spectrum (in %) per source
    std::ofstream table(kFolder + "systematics.csv");
    table << "pt,tracking,pid,material,normalisation,total\n";
    for (double pt = 0.15; pt < 20.; pt *= 1.35) {
      const double tracking = 2.0 + 1.5 * std::exp(-pt / 0.3) + 0.15 * pt;
      const double pid = 1.0 + 2.0 * std::exp(-std::pow(std::log(pt / 2.) / 0.6, 2));
      const double material = 3.0 * std::exp(-pt / 0.5) + 0.3;
      const double normalisation = 2.5;
      const double total = std::sqrt(tracking * tracking + pid * pid + material * material + normalisation * normalisation);
      table << pt << "," << tracking << "," << pid << "," << material << "," << normalisation << "," << total << "\n";
    }
  }
}

// --------------------------------------------------------------------------------------------------
// dimuon.root
// --------------------------------------------------------------------------------------------------
void WriteDimuon()
{
  TFile file((kFolder + "dimuon.root").data(), "RECREATE");
  // continuum plus resonances (mass, relative resolution, yield), shaped like the classic dimuon spectrum
  struct Resonance {
    double mass, width, yield;
  };
  const std::vector<Resonance> resonances = {{0.782, 0.012, 2.0e5}, {1.019, 0.012, 2.5e5}, {3.097, 0.010, 1.2e6}, {3.686, 0.010, 4.0e4}, {9.460, 0.010, 1.2e5}, {10.023, 0.010, 3.5e4}, {10.355, 0.010, 1.8e4}, {91.19, 0.027, 4.0e4}};
  auto density = [&](double m) {
    double value = 1.5e6 * std::pow(m, -3.2) * (1. - std::exp(-std::pow(m / 0.5, 3)));
    for (const auto& r : resonances) value += r.yield * TMath::Gaus(m, r.mass, r.width * r.mass, true);
    return value;
  };
  const auto edges = LogBins(400, 0.3, 150.);
  auto* hist = new TH1D("mMuMu", "", edges.size() - 1, edges.data());
  hist->GetXaxis()->SetTitle("#it{m}_{#mu#mu} (GeV)");
  hist->GetYaxis()->SetTitle("events / bin");
  for (int i = 1; i <= hist->GetNbinsX(); ++i) {
    double expected = 0.;
    const int nSteps = 20;
    for (int k = 0; k < nSteps; ++k) {
      const double m = hist->GetBinLowEdge(i) + (k + 0.5) * hist->GetBinWidth(i) / nSteps;
      expected += density(m) * hist->GetBinWidth(i) / nSteps;
    }
    const double observed = gRandom->Poisson(expected);
    hist->SetBinContent(i, observed);
    hist->SetBinError(i, std::sqrt(observed));
  }
  hist->Write();
}

// --------------------------------------------------------------------------------------------------
// jets/jets_R0*.root
// --------------------------------------------------------------------------------------------------
void WriteJets()
{
  gSystem->mkdir((kFolder + "jets").data(), true);
  const auto edges = LogBins(30, 20., 500.);
  for (const auto& [tag, radius] : std::vector<std::pair<std::string, double>>{{"R02", 0.2}, {"R04", 0.4}, {"R06", 0.6}}) {
    TFile file((kFolder + "jets/jets_" + tag + ".root").data(), "RECREATE");
    // larger radii collect more of the jet energy: the spectrum shifts to higher pT
    TF1 spectrum("jetSpectrum", "[0]*pow(x, -[1])*exp(-x/[2])", 20., 500.);
    spectrum.SetParameters(4.e13 * std::pow(radius / 0.4, 0.6), 5.0, 450.);
    auto* hist = new TH1D(("hJetPt_" + tag).data(), "", edges.size() - 1, edges.data());
    hist->GetXaxis()->SetTitle("#it{p}_{T}^{jet} (GeV/#it{c})");
    hist->GetYaxis()->SetTitle("d#it{N}/d#it{p}_{T} (GeV/#it{c})^{-1}");
    for (int i = 1; i <= hist->GetNbinsX(); ++i) {
      const double expected = spectrum.Integral(hist->GetBinLowEdge(i), hist->GetBinLowEdge(i + 1));
      const double observed = gRandom->Poisson(expected);
      hist->SetBinContent(i, observed / hist->GetBinWidth(i));
      hist->SetBinError(i, std::sqrt(observed) / hist->GetBinWidth(i));
    }
    hist->Write();
    if (radius == 0.4) {
      // a theory curve over a wider range than the data
      TF1 nlo("fNLO_R04", "[0]*pow(x, -[1])*exp(-x/[2])", 10., 800.);
      nlo.SetParameters(4.3e13, 5.0, 450.);
      nlo.SetNpx(1000);
      nlo.Write();
      // jet energy response: rec/gen, slightly below 1 and sharper at high pT
      auto* response = new TH2D("hJESResponse", "", 48, 20., 500., 60, 0.4, 1.6);
      response->GetXaxis()->SetTitle("#it{p}_{T}^{gen} (GeV/#it{c})");
      response->GetYaxis()->SetTitle("#it{p}_{T}^{rec} / #it{p}_{T}^{gen}");
      response->GetZaxis()->SetTitle("jets");
      for (int i = 0; i < 300000; ++i) {
        const double ptGen = 20. * std::pow(25., gRandom->Rndm());
        const double scale = 0.93 + 0.05 * (1. - std::exp(-ptGen / 150.));
        const double resolution = std::sqrt(std::pow(0.9 / std::sqrt(ptGen), 2) + std::pow(0.05, 2));
        response->Fill(ptGen, gRandom->Gaus(scale, resolution));
      }
      response->Write();
    }
  }
}

// --------------------------------------------------------------------------------------------------
// heavyion.root
// --------------------------------------------------------------------------------------------------
struct CentralityClass {
  std::string name;
  double ncoll;      // mean number of binary collisions (illustrative)
  double depth;      // strength of the suppression
  double v2max;      // maximum elliptic flow
};
const std::vector<CentralityClass> kCentralities = {{"0-10", 1500., 0.85, 0.08}, {"10-30", 750., 0.70, 0.15}, {"30-50", 260., 0.45, 0.20}};

void WriteHeavyIon(TF1& ptPP)
{
  TFile file((kFolder + "heavyion.root").data(), "RECREATE");
  // per-event pp yield density, normalised like spectra.root:data/ptSpec
  const double ppNorm = 3. / ptPP.Integral(0.1, 20.);
  auto raaModel = [](double pt, double depth) {
    // suppression strongest around 7 GeV, weaker at low and high pT
    const double supp = depth * std::exp(-std::pow(std::log(pt / 7.) / 1.6, 2));
    return (1. - supp) * (1. - std::exp(-pt / 1.2)) + 0.25 * std::exp(-pt / 1.2);
  };
  for (const auto& cent : kCentralities) {
    file.mkdir(("cent_" + cent.name).data())->cd();
    const double nEvents = 200000.;
    auto* spec = new TH1D("ptSpec", "", kPtBins.size() - 1, kPtBins.data());
    spec->GetXaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
    spec->GetYaxis()->SetTitle("1/#it{N}_{ev} d#it{N}/d#it{p}_{T} (GeV/#it{c})^{-1}");
    for (int i = 1; i <= spec->GetNbinsX(); ++i) {
      const double pt = spec->GetBinCenter(i), width = spec->GetBinWidth(i);
      const double perEvent = cent.ncoll * ppNorm * ptPP.Eval(pt) * raaModel(pt, cent.depth);
      const double counts = gRandom->Poisson(perEvent * width * nEvents);
      spec->SetBinContent(i, counts / (width * nEvents));
      spec->SetBinError(i, std::sqrt(counts) / (width * nEvents));
    }
    spec->Write();

    const int nPoints = 14;
    TGraphErrors v2(nPoints);
    for (int i = 0; i < nPoints; ++i) {
      const double pt = 0.3 + 0.5 * i;
      const double value = cent.v2max * (pt / 2.5) * std::exp(1. - pt / 2.5) + gRandom->Gaus(0., 0.003);
      v2.SetPoint(i, pt, value);
      v2.SetPointError(i, 0., 0.004 + 0.002 * pt);
    }
    v2.GetXaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
    v2.GetYaxis()->SetTitle("#it{v}_{2}");
    v2.Write("v2");
  }
  file.cd();
  // centrality estimator: forward-detector amplitude, falling with a knee for the most central events
  auto* v0m = new TH1D("hV0M", "", 250, 0., 25000.);
  v0m->GetXaxis()->SetTitle("V0M amplitude (a.u.)");
  v0m->GetYaxis()->SetTitle("events");
  TF1 amplitude("amplitude", "1./(x+300.)^0.8 * 0.5*(1.-TMath::Erf((x-20000.)/1500.))", 0., 25000.);
  amplitude.SetNpx(2000);
  for (int i = 0; i < 500000; ++i) v0m->Fill(amplitude.GetRandom());
  v0m->Write();
  // multi-dimensional histogram: pT, eta and centrality
  const int nBins[3] = {40, 16, 10};
  const double xMin[3] = {0., -0.8, 0.};
  const double xMax[3] = {10., 0.8, 100.};
  auto* sparse = new THnSparseD("hPtEtaCent", "", 3, nBins, xMin, xMax);
  sparse->GetAxis(0)->SetTitle("#it{p}_{T} (GeV/#it{c})");
  sparse->GetAxis(1)->SetTitle("#eta");
  sparse->GetAxis(2)->SetTitle("centrality (%)");
  for (int i = 0; i < 400000; ++i) {
    const double centrality = gRandom->Uniform(0., 100.);
    const double eta = gRandom->Uniform(-0.8, 0.8);
    // spectra harden towards central collisions and are slightly softer at larger |eta|
    const double meanPt = (0.75 - 0.002 * centrality) * (1. - 0.1 * std::abs(eta));
    const double x[3] = {gRandom->Exp(meanPt / 2.) + gRandom->Exp(meanPt / 2.), eta, centrality};
    sparse->Fill(x);
  }
  sparse->Write();
}
// --------------------------------------------------------------------------------------------------
// decays.root
// --------------------------------------------------------------------------------------------------
void WriteDecays()
{
  TFile file((kFolder + "decays.root").data(), "RECREATE");
  TRandom3 random(11);  // an own generator keeps all other example data unchanged
  const double mPi = 0.13957, mProton = 0.938272, mElectron = 0.000511;

  // V0 candidates (two-body decays of neutral particles) for the Armenteros-Podolanski plot: K0S -> pi+ pi-,
  // Lambda -> p pi-, anti-Lambda -> anti-p pi+, photon conversions gamma -> e+ e-, and random pairs
  TTree v0s("v0s", "V0 candidates");
  float alpha{}, qT{}, pt{};
  v0s.Branch("alpha", &alpha);
  v0s.Branch("qT", &qT);
  v0s.Branch("pt", &pt);
  struct V0Type {
    double fraction, mass, mPos, mNeg;
  };
  const std::vector<V0Type> types = {{0.45, 0.497611, mPi, mPi}, {0.25, 1.115683, mProton, mPi}, {0.18, 1.115683, mPi, mProton}, {0.12, 0., mElectron, mElectron}};
  for (int i = 0; i < 50000; ++i) {
    pt = 0.3 + random.Exp(1.2);
    if (random.Rndm() < 0.12) {  // random pairs
      alpha = random.Uniform(-1., 1.);
      qT = random.Exp(0.06);
      if (qT < 0.25) v0s.Fill();
      continue;
    }
    double r = random.Rndm();
    size_t type = 0;
    while (type + 1 < types.size() && r > types[type].fraction) r -= types[type++].fraction;
    const auto& v0 = types[type];
    // decay momentum in the rest frame; a conversion has (almost) none
    const double pStar = (v0.mass > 0.) ? std::sqrt((v0.mass * v0.mass - std::pow(v0.mPos + v0.mNeg, 2)) * (v0.mass * v0.mass - std::pow(v0.mPos - v0.mNeg, 2))) / (2. * v0.mass) : 0.;
    const double cosTheta = random.Uniform(-1., 1.);
    if (v0.mass > 0.) {
      const double energy = std::sqrt(pt * pt + v0.mass * v0.mass), beta = pt / energy, gamma = energy / v0.mass;
      const double ePos = std::sqrt(pStar * pStar + v0.mPos * v0.mPos), eNeg = std::sqrt(pStar * pStar + v0.mNeg * v0.mNeg);
      const double pLPos = gamma * (pStar * cosTheta + beta * ePos), pLNeg = gamma * (-pStar * cosTheta + beta * eNeg);
      alpha = (pLPos - pLNeg) / (pLPos + pLNeg) + random.Gaus(0., 0.01);
      qT = pStar * std::sqrt(1. - cosTheta * cosTheta) + random.Gaus(0., 0.003);
    } else {
      alpha = cosTheta * 0.95 + random.Gaus(0., 0.01);
      qT = std::abs(random.Gaus(0., 0.004));
    }
    v0s.Fill();
  }
  v0s.Write();

  // D0 -> K0S pi+ pi- for a Dalitz plot: phase space with the resonances K*(892)- -> K0S pi-, rho(770) -> pi+ pi-
  // and a little K*(892)+ (doubly Cabibbo suppressed), and a non-resonant part
  TTree d0("d0ToK0sPiPi", "D0 -> K0S pi+ pi- candidates");
  float m2KsPip{}, m2KsPim{}, m2PiPi{};
  d0.Branch("m2KsPip", &m2KsPip);
  d0.Branch("m2KsPim", &m2KsPim);
  d0.Branch("m2PiPi", &m2PiPi);
  const double mD0 = 1.86484, mK0s = 0.497611;
  TLorentzVector mother(0., 0., 0., mD0);
  const double masses[3] = {mK0s, mPi, mPi};
  TGenPhaseSpace phaseSpace;
  phaseSpace.SetDecay(mother, 3, masses);
  using cplx = std::complex<double>;
  auto breitWigner = [](double s, double mass, double width) { return 1. / cplx(mass * mass - s, -mass * width); };
  auto weight = [&](double sKsPip, double sKsPim, double sPiPi) {
    const cplx amplitude = cplx(8., 0.) + 1.0 * breitWigner(sKsPim, 0.89166, 0.0508) + std::polar(2.5, 1.2) * breitWigner(sPiPi, 0.77526, 0.1491) +
                           std::polar(0.12, -0.8) * breitWigner(sKsPip, 0.89166, 0.0508);
    return std::norm(amplitude);
  };
  double maxWeight = 0.;
  for (int pass = 0; pass < 2; ++pass) {  // the first pass finds the largest weight for the accept-reject of the second
    int accepted = 0;
    while (pass == 0 ? accepted++ < 200000 : accepted < 30000) {
      const double w = phaseSpace.Generate() * 1.;
      const TLorentzVector kS = *phaseSpace.GetDecay(0), piPlus = *phaseSpace.GetDecay(1), piMinus = *phaseSpace.GetDecay(2);
      const double sKsPip = (kS + piPlus).M2(), sKsPim = (kS + piMinus).M2(), sPiPi = (piPlus + piMinus).M2();
      const double total = w * weight(sKsPip, sKsPim, sPiPi);
      if (pass == 0) {
        maxWeight = std::max(maxWeight, total);
      } else if (random.Rndm() * 1.1 * maxWeight < total) {
        m2KsPip = sKsPip;
        m2KsPim = sKsPim;
        m2PiPi = sPiPi;
        d0.Fill();
        ++accepted;
      }
    }
  }
  d0.Write();
}
// --------------------------------------------------------------------------------------------------
// ml.root
// --------------------------------------------------------------------------------------------------
void WriteML()
{
  TFile file((kFolder + "ml.root").data(), "RECREATE");
  TRandom3 random(12);  // an own generator keeps all other example data unchanged
  // classifier scores in [0, 1] of signal and background candidates, for the training and the test sample;
  // the training sample is separated a little better than the test sample (slight overtraining)
  auto score = [&random](double mean, double width) { return 1. / (1. + std::exp(-random.Gaus(mean, width))); };
  struct Classifier {
    const char* name;
    double separation;
  };
  for (const Classifier& c : {Classifier{"BDT", 1.5}, Classifier{"DNN", 1.8}}) {
    std::map<std::string, TH1D*> hists;
    for (const char* cls : {"sig", "bkg"}) {
      for (const char* sample : {"train", "test"}) {
        auto* h = new TH1D(Form("h%s_%s_%s", c.name, cls, sample), "", 50, 0., 1.);
        h->GetXaxis()->SetTitle(Form("%s score", c.name));
        h->GetYaxis()->SetTitle("candidates");
        const bool isSignal = std::string(cls) == "sig", isTrain = std::string(sample) == "train";
        const double mean = (isSignal ? 1. : -1.) * (c.separation + (isTrain ? 0.15 : 0.));
        for (int i = 0; i < (isSignal ? 20000 : 60000); ++i) h->Fill(score(mean, 1.3));
        hists[Form("%s_%s", cls, sample)] = h;
      }
    }
    // ROC curve from the test samples: background rejection vs. signal efficiency for every cut on the score;
    // the area under the curve goes into the title, where a label can show it with <title>
    const TH1D* sig = hists["sig_test"];
    const TH1D* bkg = hists["bkg_test"];
    TGraph roc;
    double auc = 0., lastEff = 0., lastRej = 1.;
    for (int bin = sig->GetNbinsX() + 1; bin >= 0; --bin) {
      const double effSig = sig->Integral(bin, sig->GetNbinsX() + 1) / sig->Integral(0, sig->GetNbinsX() + 1);
      const double rejBkg = 1. - bkg->Integral(bin, bkg->GetNbinsX() + 1) / bkg->Integral(0, bkg->GetNbinsX() + 1);
      roc.AddPoint(effSig, rejBkg);
      auc += (effSig - lastEff) * 0.5 * (rejBkg + lastRej);
      lastEff = effSig;
      lastRej = rejBkg;
    }
    roc.SetTitle(Form("%s (AUC = %.3f)", c.name, auc));
    roc.GetXaxis()->SetTitle("signal efficiency");
    roc.GetYaxis()->SetTitle("background rejection");
    roc.Write(Form("roc_%s", c.name));
    for (auto& [key, h] : hists) {
      h->Write();
      delete h;
    }
  }
  // importance of the input features of the BDT (labelled bins)
  const std::vector<std::pair<const char*, double>> features = {
    {"#it{p}_{T}", 0.24}, {"DCA_{#it{xy}}", 0.19}, {"cos(#theta_{p})", 0.16}, {"#it{L}_{xy}", 0.13}, {"#chi^{2}_{vtx}", 0.1}, {"TPC n#sigma_{#pi}", 0.08}, {"TOF n#sigma_{K}", 0.06}, {"#eta", 0.04}};
  auto* importance = new TH1D("hFeatureImportance", "", features.size(), 0., features.size());
  for (size_t i = 0; i < features.size(); ++i) {  // most important on top in a horizontal bar chart
    importance->GetXaxis()->SetBinLabel(features.size() - i, features[i].first);
    importance->SetBinContent(features.size() - i, features[i].second);
  }
  importance->GetYaxis()->SetTitle("relative importance");
  importance->SetBarWidth(0.7);  // bars with gaps between them
  importance->SetBarOffset(0.15);
  importance->Write();
  delete importance;
}

void WriteMedical()
{
  TFile file((kFolder + "medical.root").data(), "RECREATE");
  TRandom3 random(13);  // an own generator keeps all other example data unchanged
  file.mkdir("depthDose")->cd();
  // depth-dose curve of an ion beam in water: the stopping power at residual range r grows as r^(1/p - 1) (Bragg-Kleeman rule,
  // p = 1.77, range = 0.022 mm x (E/MeV per nucleon)^1.77, a third of it for carbon ions), averaged over the straggling of
  // the range; nuclear reactions remove about 1% of the ions per cm, those of carbon leave lighter fragments beyond the peak
  auto depthDose = [&random](const char* name, double range, double straggling, double fragments) {
    TH1D h(name, "", 300, 0., 300.);
    h.GetXaxis()->SetTitle("depth in water (mm)");
    h.GetYaxis()->SetTitle("relative dose (%)");
    constexpr double p = 1.77;
    constexpr int kSteps = 400;
    for (int bin = 1; bin <= h.GetNbinsX(); ++bin) {
      const double z = h.GetBinCenter(bin);
      double dose = 0.;
      for (int k = 0; k < kSteps; ++k) {  // Gaussian range straggling, in equal steps of its cumulative distribution
        const double residual = range + straggling * TMath::NormQuantile((k + 0.5) / kSteps) - z;
        if (residual > 0.5) dose += std::pow(residual, 1. / p - 1.) * (1. - 0.001 * z);  // half a bin keeps the peak finite
      }
      h.SetBinContent(bin, dose / kSteps);
    }
    h.Scale(100. / h.GetMaximum());
    for (int bin = 1; bin <= h.GetNbinsX(); ++bin) {
      const double z = h.GetBinCenter(bin);
      double dose = h.GetBinContent(bin) + fragments * std::exp(-(z - range) / 80.) * 0.5 * (1. + TMath::Erf((z - range) / straggling));
      dose *= random.Gaus(1., 0.004);  // statistical fluctuations of the simulation
      h.SetBinContent(bin, dose);
      h.SetBinError(bin, 0.004 * dose);
    }
    h.Write();
  };
  auto range = [](double energyPerNucleon) { return 0.022 * std::pow(energyPerNucleon, 1.77); };              // protons, mm
  auto straggling = [](double rangeMM) { return std::hypot(0.12 * std::pow(rangeMM / 10., 0.935), 1.); };  // and 1 mm energy spread
  for (int energy : {100, 150, 200}) {
    depthDose(Form("proton_%dMeV", energy), range(energy), straggling(range(energy)), 0.);
  }
  const double carbonRange = range(280.) / 3.;
  depthDose("carbon_280MeVu", carbonRange, std::hypot(0.12 * std::pow(carbonRange / 10., 0.935) / std::sqrt(12.), 0.5), 9.);

  // dose of a two-field proton plan in a transverse slice: each field covers the target (an ellipse) with half the prescribed
  // dose, enters with half of that in front of the target and stops behind it, without exit dose
  file.mkdir("plan")->cd();
  TH2D doseMap("doseMap", "", 100, -100., 100., 100, -100., 100.);
  doseMap.GetXaxis()->SetTitle("#it{x} (mm)");
  doseMap.GetYaxis()->SetTitle("#it{y} (mm)");
  doseMap.GetZaxis()->SetTitle("dose (% of prescribed)");
  constexpr double x0 = 10., y0 = -5., a = 32., b = 24.;  // target centre and half axes, mm
  constexpr double edge = 3.5;                           // width of the dose fall-off, mm
  auto step = [](double u) { return 0.5 * (1. + TMath::Erf(u)); };
  // one field along the depth d (lateral position l) through an ellipse of half axes along (ad) and across (al) the beam
  auto field = [&step](double d, double l, double d0, double l0, double ad, double al) {
    const double lateral = step((al - std::abs(l - l0)) / edge);
    const double half = ad * std::sqrt(std::max(0., 1. - std::pow((l - l0) / al, 2.)));
    const double entrance = 0.5 + 0.5 * step((d - (d0 - half)) / edge);  // plateau in front of the target, full dose inside it
    return 50. * lateral * entrance * step(((d0 + half) - d) / edge);   // no dose behind the distal edge
  };
  for (int ix = 1; ix <= doseMap.GetNbinsX(); ++ix) {
    for (int iy = 1; iy <= doseMap.GetNbinsY(); ++iy) {
      const double x = doseMap.GetXaxis()->GetBinCenter(ix), y = doseMap.GetYaxis()->GetBinCenter(iy);
      const double dose = field(x, y, x0, y0, a, b)      // field 1 from the left, along x
                          + field(-y, x, -y0, x0, b, a);  // field 2 from the top, along -y
      if (dose > 1.) doseMap.SetBinContent(ix, iy, dose * random.Gaus(1., 0.005));  // below 1% nothing is scored
    }
  }
  doseMap.Write();
}

// strong-field ionisation of rare-gas atoms by femtosecond pulses of a Ti:sapphire laser (800 nm, photon energy 1.55 eV)
void WriteStrongField(TFile& file)
{
  TRandom3 random(17);
  file.mkdir("strongField")->cd();
  constexpr double kPhoton = 1.55;
  auto ponderomotive = [](double intensity) { return 0.597 * intensity; };  // U_p (eV) at 800 nm, intensity in 1e13 W/cm^2
  auto order = [&random](double ratio) {                                    // number of photons above the lowest open channel
    int n = 0;
    while (random.Uniform() < ratio) ++n;
    return n;
  };
  {  // xenon (ionisation energy 12.13 eV, at least 8 photons): above-threshold ionisation with Freeman resonances. The peaks
    // of direct ionisation sit at n hbar omega - IP - U_p and move down with the intensity at which the electron is set free;
    // the AC Stark shift brings Rydberg states (nf, binding energy E_b) into resonance during the pulse, and electrons
    // ionised through them leave with k hbar omega - E_b, at energies that do not depend on the intensity
    constexpr double kIP = 12.13;
    for (const int intensity : {1, 2, 4}) {
      const double up = ponderomotive(intensity);
      const double ratio = 0.3 * std::sqrt(intensity);
      std::vector<std::pair<double, double>> resonances;  // binding energy, weight
      double total = 0.;
      for (int n = 4; n <= 8; ++n) {
        const double binding = 13.606 / std::pow(n - 0.05, 2.);
        for (int m = 8; m <= 10; ++m) {  // m photons reach the shifted state at U_p = m hbar omega - IP + E_b
          const double upResonance = m * kPhoton - kIP + binding;
          if (upResonance <= 0. || upResonance > up) continue;
          resonances.emplace_back(binding, std::pow(upResonance / up, 5.5) / std::pow(n, 3.));
          total += resonances.back().second;
        }
      }
      TH1D spectrum(Form("xenon_%de13", intensity), "", 400, 0., 8.);
      spectrum.GetXaxis()->SetTitle("electron energy (eV)");
      spectrum.GetYaxis()->SetTitle("electrons per 20 meV");
      const int nElectrons = 200000 * intensity * intensity;
      for (int i = 0; i < nElectrons; ++i) {
        double energy{};
        if (!resonances.empty() && random.Uniform() < 0.4) {
          double pick = random.Uniform(total);
          auto it = resonances.begin();
          while (pick > it->second && std::next(it) != resonances.end()) pick -= (it++)->second;
          energy = (1 + order(ratio)) * kPhoton - it->first + random.Gaus(0., 0.012);
        } else {  // the rate grows as I^8 and the focal volume at intensity I as I^-2.5: born mostly near the peak
          const double upBirth = up * std::pow(random.Uniform(), 1. / 6.5);
          const int lowest = static_cast<int>(std::ceil((kIP + upBirth) / kPhoton));  // channel closing
          energy = (lowest + order(ratio)) * kPhoton - kIP - upBirth;
        }
        energy += random.Gaus(0., 0.01 + 0.01 * energy);  // spectrometer resolution
        if (energy > 0.) spectrum.Fill(energy);
      }
      spectrum.Write();
    }
  }
  {  // argon (15.76 eV) at 1e14 W/cm^2: direct electrons up to 2 U_p, a plateau of rescattered electrons up to the cutoff
    // at 10 U_p, the ATI peaks on both
    constexpr double kIP = 15.76;
    const double up = ponderomotive(10.);
    TH1D spectrum("argon_1e14", "", 320, 0., 80.);
    spectrum.GetXaxis()->SetTitle("electron energy (eV)");
    spectrum.GetYaxis()->SetTitle("electrons per 0.25 eV");
    const double firstPeak = std::fmod(-kIP - up, kPhoton) + kPhoton;
    for (int bin = 1; bin <= spectrum.GetNbinsX(); ++bin) {
      const double e = spectrum.GetBinCenter(bin);
      const double peaks = 1. + 0.6 * std::cos(2. * TMath::Pi() * (e - firstPeak) / kPhoton);
      const double direct = std::exp(-e / (0.3 * up));
      const double plateau = 2.e-4 * (1. + 0.5 * e / (10. * up)) / (1. + std::exp((e - 10. * up) / (0.35 * up)));
      const double counts = random.Poisson(2.e6 * (direct + plateau) * peaks + 0.5);
      spectrum.SetBinContent(bin, counts);
      spectrum.SetBinError(bin, std::sqrt(std::max(counts, 1.)));
    }
    spectrum.Write();
  }
  {  // velocity-map imaging of xenon: the slice through the momentum sphere (z along the laser polarisation) shows the ATI
    // rings, each with an angular distribution 1 + beta2 P2(cos theta) + beta4 P4 + beta6 P6, and some slow isotropic electrons
    struct Ring {
      double energy, beta2, beta4, beta6, weight;
    };
    const std::vector<Ring> rings = {{1.0, 1.4, 1.1, 0.6, 0.5}, {2.55, 1.6, 0.5, 0., 0.3}, {4.1, 1.9, 0.2, 0., 0.12}};
    auto distribution = [](const Ring& ring, double c) {
      const double c2 = c * c;
      return 1. + ring.beta2 * 0.5 * (3. * c2 - 1.) + ring.beta4 * 0.125 * ((35. * c2 - 30.) * c2 + 3.) +
             ring.beta6 * 0.0625 * (((231. * c2 - 315.) * c2 + 105.) * c2 - 5.);
    };
    constexpr double kHartree = 27.211;  // momenta in atomic units
    TTree tree("vmi", "photoelectrons");
    float px{}, pz{};
    tree.Branch("px", &px);
    tree.Branch("pz", &pz);
    // the angular distributions of the two inner rings, binned as in the example plot, for the fits
    const std::vector<std::pair<double, double>> cuts = {{0.8, 1.2}, {2.3, 2.8}};
    std::vector<TH1D> angular;
    for (size_t i = 0; i < cuts.size(); ++i) angular.emplace_back(Form("pad%zu", i), "", 40, -1., 1.);
    for (auto& h : angular) h.SetDirectory(nullptr);
    for (int i = 0; i < 100000; ++i) {
      double p{}, c{};
      double pick = random.Uniform();
      if (pick < 0.08) {  // slow electrons, isotropic
        p = std::sqrt(2. * random.Exp(0.6) / kHartree);
        c = random.Uniform(-1., 1.);
      } else {
        pick = random.Uniform(0.92);
        size_t r = 0;
        while (r + 1 < rings.size() && pick > rings[r].weight) pick -= rings[r++].weight;
        const Ring& ring = rings[r];
        const double maximum = 1. + ring.beta2 + ring.beta4 + ring.beta6;  // at cos theta = +-1
        do {
          c = random.Uniform(-1., 1.);
        } while (random.Uniform(maximum) > distribution(ring, c));
        p = std::sqrt(2. * ring.energy / kHartree) * random.Gaus(1., 0.015);
      }
      px = static_cast<float>(p * std::sqrt(1. - c * c) * (random.Uniform() < 0.5 ? -1. : 1.) + random.Gaus(0., 0.004));
      pz = static_cast<float>(p * c + random.Gaus(0., 0.004));
      tree.Fill();
      const double energy = 0.5 * (px * px + pz * pz) * kHartree, cosTheta = pz / std::hypot(px, pz);  // as defined in the example plot
      for (size_t k = 0; k < cuts.size(); ++k) {
        if (energy > cuts[k].first && energy < cuts[k].second) angular[k].Fill(cosTheta);
      }
    }
    tree.Write();
    for (size_t k = 0; k < cuts.size(); ++k) {
      TF1 fit(Form("fitRing%zu", k + 1), "[0]*(1 + [1]*0.5*(3*x^2-1) + [2]*0.125*(35*x^4-30*x^2+3) + [3]*0.0625*(231*x^6-315*x^4+105*x^2-5))", -1., 1.);
      fit.SetParameters(angular[k].GetMaximum() / 3., 1., 0.5, 0.);
      angular[k].Fit(&fit, "Q0N");
      fit.SetTitle(Form("#beta_{2} = %.2f, #beta_{4} = %.2f, #beta_{6} = %.2f", fit.GetParameter(1), fit.GetParameter(2), fit.GetParameter(3)));
      fit.SetNpx(500);
      fit.Write();
    }
  }
}

// the hydrogen atom: probability densities of orbitals in the x-z plane, and radial densities r^2 |R_nl|^2 (lengths in a_0)
void WriteOrbitals(TFile& file)
{
  file.mkdir("orbitals")->cd();
  const double pi = TMath::Pi();
  auto r21 = [](double r) { return r * std::exp(-r / 2.) / (2. * std::sqrt(6.)); };
  auto r31 = [](double r) { return 8. / (27. * std::sqrt(6.)) * r * (1. - r / 6.) * std::exp(-r / 3.); };
  auto r32 = [](double r) { return 4. / (81. * std::sqrt(30.)) * r * r * std::exp(-r / 3.); };
  struct Orbital {
    const char* name;
    std::function<double(double, double, double)> psi;  // of r, cos theta and the sign of x (phi = 0 or pi)
  };
  const std::vector<Orbital> orbitals = {
    {"psi_2pz", [&](double r, double c, double) { return r21(r) * std::sqrt(3. / (4. * pi)) * c; }},
    {"psi_3pz", [&](double r, double c, double) { return r31(r) * std::sqrt(3. / (4. * pi)) * c; }},
    {"psi_3dz2", [&](double r, double c, double) { return r32(r) * std::sqrt(5. / (16. * pi)) * (3. * c * c - 1.); }},
    {"psi_3dxz", [&](double r, double c, double sign) { return r32(r) * std::sqrt(15. / (4. * pi)) * std::sqrt(1. - c * c) * c * sign; }}};
  for (const auto& orbital : orbitals) {
    TH2D map(orbital.name, "", 160, -20., 20., 160, -20., 20.);
    map.GetXaxis()->SetTitle("#it{x} (#it{a}_{0})");
    map.GetYaxis()->SetTitle("#it{z} (#it{a}_{0})");
    map.GetZaxis()->SetTitle("|#psi|^{2} (10^{-3} #it{a}_{0}^{-3})");
    for (int ix = 1; ix <= map.GetNbinsX(); ++ix) {
      for (int iz = 1; iz <= map.GetNbinsY(); ++iz) {
        const double x = map.GetXaxis()->GetBinCenter(ix), z = map.GetYaxis()->GetBinCenter(iz);
        const double r = std::hypot(x, z);
        const double psi = orbital.psi(r, z / r, x < 0. ? -1. : 1.);
        map.SetBinContent(ix, iz, 1.e3 * psi * psi);
      }
    }
    map.Write();
  }
  const std::vector<std::pair<const char*, const char*>> radial = {
    {"radial_1s", "4*x^2*exp(-2*x)"},
    {"radial_2s", "0.5*x^2*(1-x/2)^2*exp(-x)"},
    {"radial_2p", "x^4*exp(-x)/24"},
    {"radial_3s", "4./27*x^2*(1-2*x/3+2*x^2/27)^2*exp(-2*x/3)"},
    {"radial_3p", "64./4374*x^4*(1-x/6)^2*exp(-2*x/3)"},
    {"radial_3d", "16./196830*x^6*exp(-2*x/3)"}};
  for (const auto& [name, formula] : radial) {
    TF1 density(name, formula, 0., 30.);
    density.SetNpx(1000);
    density.Write();
  }
}

// the photoelectric effect: Millikan's measurement of h, photocurrents, and the attenuation of photons in lead
void WritePhotoeffect(TFile& file)
{
  TRandom3 random(18);
  file.mkdir("photoeffect")->cd();
  constexpr double kPlanck = 0.41357;  // h in eV per 1e14 Hz
  constexpr double kWork = 2.1;        // work function of the caesium cathode (eV)
  auto frequency = [](double wavelength) { return 2997.92458 / wavelength; };  // 1e14 Hz, wavelength in nm
  {  // stopping voltage for the lines of a mercury lamp: e U = h nu - W
    TGraphErrors stopping;
    for (const double wavelength : {365.0, 404.7, 435.8, 546.1, 577.0}) {
      const double nu = frequency(wavelength);
      stopping.AddPointError(nu, kPlanck * nu - kWork + random.Gaus(0., 0.025), 0., 0.03);
    }
    stopping.Write("stoppingVoltage");
    TF1 fit("fitStopping", "pol1", 4., 9.);
    stopping.Fit(&fit, "Q0N");
    constexpr double kScale = 16.02177;  // V / 1e14 Hz -> 1e-34 J s
    fit.SetTitle(Form("#it{h} = (%.2f #pm %.2f) #times 10^{-34} J s", fit.GetParameter(1) * kScale, fit.GetParError(1) * kScale));
    fit.Write();
  }
  {  // photocurrent against the voltage between anode and cathode: it sets in at minus the stopping voltage and saturates
    for (const auto& [wavelength, saturation] : std::vector<std::pair<int, double>>{{365, 8.}, {436, 12.}, {546, 6.}}) {
      const double stop = kPlanck * frequency(wavelength) - kWork;
      TGraphErrors current;
      for (int i = 0; i <= 50; ++i) {
        const double u = -2. + 0.1 * i, x = u + stop;
        const double ideal = 0.02 + ((x > 0.) ? saturation * x * x / (x * x + 0.36) : 0.);
        const double error = 0.01 * ideal + 0.03;
        current.AddPointError(u, ideal + random.Gaus(0., error), 0., error);
      }
      current.Write(Form("current_%dnm", wavelength));
    }
  }
  {  // mass attenuation coefficient of lead (cm^2/g, without coherent scattering): the photoeffect with its K and L edges,
    // Compton scattering (Klein-Nishina, damped by the binding of the electrons below 100 keV) and pair production
    auto loglog = [](const std::vector<std::pair<double, double>>& table, double e) {  // power law between the points
      for (size_t i = 1; i < table.size(); ++i) {
        if (e <= table[i].first) {
          const auto& [e0, v0] = table[i - 1];
          const auto& [e1, v1] = table[i];
          return v0 * std::pow(v1 / v0, std::log(e / e0) / std::log(e1 / e0));
        }
      }
      return table.back().second;
    };
    // photoeffect in segments between the absorption edges (keV); each segment is a table of its own
    const std::vector<std::vector<std::pair<double, double>>> photo = {
      {{10., 125.}, {13.035, 62.}},
      {{13.035, 152.}, {15.2, 108.}},
      {{15.2, 148.}, {15.86, 135.}},
      {{15.86, 156.}, {20., 82.}, {30., 28.5}, {40., 13.4}, {50., 7.4}, {60., 4.6}, {80., 2.15}, {88.0, 1.70}},
      {{88.0, 7.4}, {100., 5.2}, {150., 1.75}, {200., 0.83}, {300., 0.29}, {500., 0.080}, {1000., 0.018}, {2000., 0.0049},
       {5000., 0.0014}, {10000., 0.00065}, {100000., 0.00006}}};
    const std::vector<std::pair<double, double>> pair = {{1250., 0.00012}, {1500., 0.0008}, {2000., 0.0031}, {3000., 0.0085},
                                                         {5000., 0.019}, {10000., 0.036}, {20000., 0.053}, {50000., 0.072}, {100000., 0.082}};
    auto compton = [](double e) {
      const double k = e / 511.;  // photon energy in units of the electron mass
      const double sigma = 2. * TMath::Pi() * 7.9407e-26 *
                           ((1. + k) / (k * k) * (2. * (1. + k) / (1. + 2. * k) - std::log(1. + 2. * k) / k) + std::log(1. + 2. * k) / (2. * k) -
                            (1. + 3. * k) / std::pow(1. + 2. * k, 2.));  // cm^2 per electron
      return sigma * 6.02214e23 * 82. / 207.2 * (1. - std::exp(-e / 45.));
    };
    TGraph gPhoto, gCompton, gPair, gTotal;
    for (size_t s = 0; s < photo.size(); ++s) {
      const double low = photo[s].front().first, high = (s + 1 < photo.size()) ? photo[s].back().first : 100000.;
      constexpr int kSteps = 60;  // points per decade
      const int n = std::max(2, static_cast<int>(kSteps * std::log10(high / low)));
      for (int i = 0; i <= n; ++i) {
        const double e = low * std::pow(high / low, static_cast<double>(i) / n) * (i == 0 ? 1.000001 : i == n ? 0.999999 : 1.);
        const double tau = loglog(photo[s], e), sigma = compton(e);
        const double kappa = (e < 1022.) ? 0. : (e < 1250.) ? 0.00012 * std::pow((e - 1022.) / 228., 2.) : loglog(pair, e);
        gPhoto.AddPoint(e / 1000., tau);
        gCompton.AddPoint(e / 1000., sigma);
        if (kappa > 1e-5) gPair.AddPoint(e / 1000., kappa);
        gTotal.AddPoint(e / 1000., tau + sigma + kappa);
      }
    }
    gPhoto.Write("lead_photo");
    gCompton.Write("lead_compton");
    gPair.Write("lead_pair");
    gTotal.Write("lead_total");
  }
}

// laser spectroscopy and coherent control: saturated absorption in rubidium vapour and Rabi oscillations of a two-level atom
void WriteLaserSpectroscopy(TFile& file)
{
  TRandom3 random(19);
  file.mkdir("laser")->cd();
  {  // probe transmission through a vapour cell over the 87Rb D2 lines F = 2 -> F' = 1, 2, 3 (relative strengths 1 : 5 : 14):
    // the Doppler profile alone, and with a counter-propagating pump that burns Lamb dips at the transitions and crossover
    // resonances halfway between them (atoms moving such that the pump drives one transition and the probe the other)
    const std::vector<std::pair<double, double>> lines = {{-156.9, 1.}, {0., 5.}, {266.7, 14.}};  // MHz from F' = 2
    constexpr double kDoppler = 220., kWidth = 9.;  // sigma of the Doppler profile and half width of the dips (MHz)
    auto gauss = [](double x) { return std::exp(-0.5 * x * x / (kDoppler * kDoppler)); };
    auto lorentz = [](double x) { return kWidth * kWidth / (x * x + kWidth * kWidth); };
    auto absorption = [&](double nu, bool pump) {
      double alpha = 0.;
      for (const auto& [nu0, strength] : lines) alpha += strength * gauss(nu - nu0) * (pump ? 1. - 0.5 * lorentz(nu - nu0) : 1.);
      if (pump) {
        for (size_t i = 0; i < lines.size(); ++i) {
          for (size_t j = i + 1; j < lines.size(); ++j) {
            const double centre = 0.5 * (lines[i].first + lines[j].first);
            alpha -= 0.5 * std::sqrt(lines[i].second * lines[j].second) * gauss(0.5 * (lines[i].first - lines[j].first)) * lorentz(nu - centre);
          }
        }
      }
      return 0.6 * alpha / 17.;  // optical depth, about 0.6 at the strongest absorption
    };
    TGraph probe, pumped;
    for (int i = 0; i <= 1400; ++i) {
      const double nu = -700. + i;
      probe.AddPoint(nu, std::exp(-absorption(nu, false)) + random.Gaus(0., 0.002));
      pumped.AddPoint(nu, std::exp(-absorption(nu, true)) + random.Gaus(0., 0.002));
    }
    probe.Write("probeOnly");
    pumped.Write("withPump");
  }
  {  // excited-state population after a resonant or detuned pulse: Rabi frequency 1 MHz, decoherence time 2.5 us, each point
    // measured with 200 atoms; the detuning lowers the amplitude and speeds up the oscillation
    for (const int detuning : {0, 1, 2}) {  // MHz
      const double omega = 2. * TMath::Pi() * std::sqrt(1. + detuning * detuning);  // generalised Rabi frequency, rad/us
      const double amplitude = 1. / (1. + detuning * detuning);
      const std::string formula = Form("%.6f*0.5*(1-exp(-x/2.5)*cos(%.6f*x))", amplitude, omega);
      TGraphErrors measured;
      for (int i = 0; i <= 60; ++i) {
        const double t = 0.05 * i;
        const double p = amplitude * 0.5 * (1. - std::exp(-t / 2.5) * std::cos(omega * t));
        const double fraction = random.Binomial(200, p) / 200.;
        measured.AddPointError(t, fraction, 0., std::sqrt(std::max(fraction * (1. - fraction), 1. / 200.) / 200.));
      }
      measured.Write(Form("rabi_%dMHz", detuning));
      TF1 theory(Form("theory_%dMHz", detuning), formula.data(), 0., 3.);
      theory.SetNpx(600);
      theory.Write();
    }
  }
}

// photoelectron angular distributions with linearly polarised light (polarisation at angle 0): dsigma/dOmega in units of sigma/4pi is
// 1 + beta P2(cos theta), for He 1s (s -> p, beta = 2 at any photon energy: a pure cos^2 dipole) and Ar 3p at 21.2 eV (beta = 0.88),
// as polar graphs (angle in radians, radius the cross section): measured points every 15 degrees and the curve of the distribution
void WritePhotoelectronAngles(TFile& file)
{
  TRandom3 random(31);  // an own generator keeps all other example data unchanged
  file.mkdir("angular")->cd();
  auto distribution = [](double beta, double theta) {
    const double c = std::cos(theta);
    return 1. + beta * 0.5 * (3. * c * c - 1.);
  };
  for (const auto& [name, beta] : std::vector<std::pair<std::string, double>>{{"he1s", 2.}, {"ar3p", 0.88}}) {
    constexpr int kPoints = 24;
    TGraphPolar measured(kPoints);
    for (int i = 0; i < kPoints; ++i) {
      const double theta = i * TMath::TwoPi() / kPoints;
      const double value = distribution(beta, theta);
      const double error = 0.04 + 0.03 * value;  // statistics plus a flat part from the background subtraction
      measured.SetPoint(i, theta, std::max(0., value + random.Gaus(0., error)));
      measured.SetPointError(i, 0., error);
    }
    measured.Write(name.data());
    constexpr int kCurve = 361;  // closed: the last point is the first
    TGraphPolar curve(kCurve);
    for (int i = 0; i < kCurve; ++i) {
      const double theta = i * TMath::TwoPi() / (kCurve - 1);
      curve.SetPoint(i, theta, distribution(beta, theta));
    }
    curve.Write((name + "_model").data());
  }
}

void WriteAtomic()
{
  TFile file((kFolder + "atomic.root").data(), "RECREATE");
  TRandom3 random(14);  // an own generator keeps all other example data unchanged
  // collinear laser spectroscopy: fluorescence counts while the laser frequency is scanned over four hyperfine components
  // (Voigt profiles: Doppler and natural width), on a flat background of scattered laser light
  const char* lines = "[0] + [1]*(0.55*TMath::Voigt(x+1820.-[2],[3],[4]) + 0.35*TMath::Voigt(x+1240.-[2],[3],[4])"
                      " + TMath::Voigt(x-610.-[2],[3],[4]) + 0.6*TMath::Voigt(x-1390.-[2],[3],[4]))";
  TF1 truth("truth", lines, -3000., 3000.);
  truth.SetParameters(4000., 6000000., 12., 38., 22.);  // background, line strength, centroid shift (MHz), Doppler sigma, natural FWHM
  TH1D scan("hScan", "", 300, -3000., 3000.);
  scan.GetXaxis()->SetTitle("laser frequency offset (MHz)");
  scan.GetYaxis()->SetTitle("counts per 20 MHz");
  for (int bin = 1; bin <= scan.GetNbinsX(); ++bin) {
    const double counts = random.Poisson(truth.Eval(scan.GetBinCenter(bin)));
    scan.SetBinContent(bin, counts);
    scan.SetBinError(bin, std::sqrt(std::max(counts, 1.)));
  }
  scan.Write();
  TF1 fit("fitScan", lines, -3000., 3000.);
  fit.SetParameters(3500., 5000000., 0., 30., 15.);
  scan.Fit(&fit, "Q0N");
  fit.SetNpx(2000);
  fit.Write();

  WriteStrongField(file);
  WriteOrbitals(file);
  WritePhotoeffect(file);
  WriteLaserSpectroscopy(file);
  WritePhotoelectronAngles(file);
}

void WriteAccelerator()
{
  TFile file((kFolder + "accelerator.root").data(), "RECREATE");
  TRandom3 random(15);  // an own generator keeps all other example data unchanged
  // transverse beam profile on a screen: a flat Gaussian core with a faint halo around it
  TH2D spot("hBeamSpot", "", 120, -6., 6., 120, -6., 6.);
  spot.GetXaxis()->SetTitle("#it{x} (mm)");
  spot.GetYaxis()->SetTitle("#it{y} (mm)");
  spot.GetZaxis()->SetTitle("intensity (a.u.)");
  for (int i = 0; i < 400000; ++i) {
    const bool halo = random.Uniform() < 0.05;
    spot.Fill(random.Gaus(0.3, halo ? 3.0 : 1.4), random.Gaus(-0.2, halo ? 1.6 : 0.7));
  }
  spot.Write();
  // horizontal phase space of the particles of a bunch, from the Twiss parameters alpha, beta and the emittance:
  // x = sqrt(eps beta) u, x' = sqrt(eps / beta) (v - alpha u) with u, v standard normal
  constexpr double alpha = -1.2, beta = 8., emittance = 0.5;  // beta in mm/mrad (= m), emittance in mm mrad
  TTree tree("beam", "particles of a bunch");
  float xStored{}, xpStored{};
  tree.Branch("x", &xStored);
  tree.Branch("xp", &xpStored);
  double sxx = 0., spp = 0., sxp = 0.;
  constexpr int kParticles = 30000;
  for (int i = 0; i < kParticles; ++i) {
    const double u = random.Gaus(), v = random.Gaus();
    const double x = std::sqrt(emittance * beta) * u, xp = std::sqrt(emittance / beta) * (v - alpha * u);
    sxx += x * x;
    spp += xp * xp;
    sxp += x * xp;
    xStored = static_cast<float>(x);
    xpStored = static_cast<float>(xp);
    tree.Fill();
  }
  tree.Write();
  // the rms ellipse gamma x^2 + 2 alpha x x' + beta x'^2 = eps, with the emittance measured from the particles in its title
  const double measured = std::sqrt(sxx * spp - sxp * sxp) / kParticles;
  TGraph ellipse;
  for (int i = 0; i <= 200; ++i) {
    const double t = 2. * TMath::Pi() * i / 200.;
    ellipse.AddPoint(std::sqrt(emittance * beta) * std::cos(t), -std::sqrt(emittance / beta) * (alpha * std::cos(t) + std::sin(t)));
  }
  ellipse.SetTitle(Form("%.3f", measured));
  ellipse.Write("rmsEllipse");
  // the beta functions along three cells of a FODO lattice (thin quadrupoles, 90 degrees phase advance per cell): the periodic
  // Twiss parameters at the start of a cell, carried through drifts and lenses with the transfer matrices
  file.mkdir("lattice")->cd();
  {
    constexpr double kCell = 20.;  // m
    const double kFocal = kCell / (4. * std::sin(TMath::Pi() / 4.));  // sin(mu/2) = L / 4f
    for (const auto& [name, sign] : {std::pair<const char*, double>{"betaX", 1.}, std::pair<const char*, double>{"betaY", -1.}}) {
      // a cell: focusing lens (half), drift, defocusing lens, drift, focusing lens (half), for the plane given by the sign
      auto lens = [](double f) { return std::array<double, 4>{1., 0., -1. / f, 1.}; };
      auto drift = [](double l) { return std::array<double, 4>{1., l, 0., 1.}; };
      auto times = [](const std::array<double, 4>& a, const std::array<double, 4>& b) {  // a * b
        return std::array<double, 4>{a[0] * b[0] + a[1] * b[2], a[0] * b[1] + a[1] * b[3], a[2] * b[0] + a[3] * b[2], a[2] * b[1] + a[3] * b[3]};
      };
      const double fF = sign * 2. * kFocal, fD = -sign * kFocal;  // the half lens at each end of the cell has twice the focal length
      const auto cell = times(lens(fF), times(drift(kCell / 2.), times(lens(fD), times(drift(kCell / 2.), lens(fF)))));
      const double cosMu = 0.5 * (cell[0] + cell[3]), sinMu = std::sqrt(1. - cosMu * cosMu);
      double beta = cell[1] / sinMu, alpha = (cell[0] - cell[3]) / (2. * sinMu);
      TGraph graph;
      constexpr double kStep = 0.1;
      auto through = [&](const std::array<double, 4>& m) {  // Twiss parameters behind the element m
        const double gamma = (1. + alpha * alpha) / beta;
        const double b = m[0] * m[0] * beta - 2. * m[0] * m[1] * alpha + m[1] * m[1] * gamma;
        const double a = -m[0] * m[2] * beta + (m[0] * m[3] + m[1] * m[2]) * alpha - m[1] * m[3] * gamma;
        beta = b;
        alpha = a;
      };
      double s = 0.;
      for (int c = 0; c < 3; ++c) {
        through(lens(fF));
        for (const double f : {fD, fF}) {  // a drift of half a cell, then the next lens (the half lens closing the cell)
          for (int i = 0; i < static_cast<int>(std::lround(kCell / 2. / kStep)); ++i) {
            graph.AddPoint(s, beta);
            through(drift(kStep));
            s += kStep;
          }
          graph.AddPoint(s, beta);
          if (f == fD) through(lens(fD));
        }
        through(lens(fF));
      }
      graph.Write(name);
    }
  }
}

// --------------------------------------------------------------------------------------------------
// heavyion.root (flow/, meanPt/), nuclear.root, neutrino.root, searches.root, neutronstars.root
// --------------------------------------------------------------------------------------------------

// identified-particle flow, flow harmonics and mean pT, added to heavyion.root
void WriteFlowAndMeanPt()
{
  TFile file((kFolder + "heavyion.root").data(), "UPDATE");
  TRandom3 random(20);
  file.mkdir("flow")->cd();
  {  // v2(pT) of pions, kaons and protons in Pb-Pb 30-40%: the quarks of a hadron carry the flow, so v2/n_q is one curve of
    // the transverse kinetic energy per quark, KET/n_q (mass ordering at low pT, baryons above mesons at intermediate pT)
    auto perQuark = [](double x) { return 0.085 * x / std::sqrt(x * x + 0.09) * (1. - 0.1 * x); };
    const std::vector<double> pts = {0.3, 0.5, 0.7, 0.9, 1.1, 1.4, 1.75, 2.25, 2.75, 3.5, 4.5, 5.5};
    struct Hadron {
      const char* name;
      double mass;
      int quarks;
    };
    for (const Hadron& hadron : {Hadron{"pi", 0.13957, 2}, Hadron{"K", 0.49368, 2}, Hadron{"p", 0.93827, 3}}) {
      TGraphErrors v2, scaled;
      for (const double pt : pts) {
        const double ket = std::sqrt(pt * pt + hadron.mass * hadron.mass) - hadron.mass;
        const double error = 0.002 + 0.03 * hadron.quarks * perQuark(ket / hadron.quarks) * (pt > 3. ? 2. : 1.);
        const double value = hadron.quarks * perQuark(ket / hadron.quarks) + random.Gaus(0., error);
        v2.AddPointError(pt, value, 0., error);
        scaled.AddPointError(ket / hadron.quarks, value / hadron.quarks, 0., error / hadron.quarks);
      }
      v2.Write(Form("v2_%s", hadron.name));
      scaled.Write(Form("v2ncq_%s", hadron.name));
    }
  }
  {  // integrated flow harmonics against centrality: v2 follows the almond shape of the overlap, v3 and v4 the fluctuations
    const std::vector<std::pair<double, double>> classes = {{0., 5.}, {5., 10.}, {10., 20.}, {20., 30.}, {30., 40.}, {40., 50.}, {50., 60.}, {60., 70.}};
    const std::vector<std::function<double(double)>> harmonics = {[](double c) { return 0.028 + 0.0028 * c - 0.000027 * c * c; },
                                                                  [](double c) { return 0.021 + 0.00022 * c - 0.0000025 * c * c; },
                                                                  [](double c) { return 0.010 + 0.00006 * c; }};
    for (size_t n = 0; n < harmonics.size(); ++n) {
      TGraphErrors vn;
      for (const auto& [low, high] : classes) {
        const double c = 0.5 * (low + high), error = 0.0006 + 0.01 * harmonics[n](c);
        vn.AddPointError(c, harmonics[n](c) + random.Gaus(0., error), 0.5 * (high - low), error);
      }
      vn.Write(Form("v%zu", n + 2));
    }
  }
  file.mkdir("meanPt")->cd();
  {  // mean pT against the charged-particle multiplicity for pp at five energies, p-Pb at two, Xe-Xe and Pb-Pb at two: all start
    // alike and stay flat for the first few particles; pp then rises ever more steeply (in log N_ch), p-Pb follows pp and bends
    // away from it above some ten particles, and in A-A collisions, where many independent nucleon-nucleon collisions add up, the
    // mean pT rises in a step up to about 50 particles and then grows slowly up to the most central collisions; each system as
    // points with their statistical uncertainties and as a band of the systematic ones (_syst)
    auto pp = [](double scale) { return [scale](double n) { return 0.49 + scale * 0.0098 * std::pow(std::log(n), 2.53); }; };
    auto pPb = [](double scale, double bend) {
      return [scale, bend](double n) { return 0.49 + scale * 0.0098 * std::pow(std::log(n), 2.53) / (1. + std::pow(n / bend, 1.48)); };
    };
    auto aa = [](double step, double slope) {
      return [step, slope](double n) {
        const double x = std::log(n);
        return 0.49 + step / (1. + std::exp(-(x - 2.4) / 0.45)) + slope * 0.5 * std::log1p(std::exp((x - 3.5) / 0.5));
      };
    };
    struct System {
      const char* name;
      double maxNch;
      std::function<double(double)> meanPt;
    };
    const std::vector<System> systems = {
      {"PbPb_5TeV", 3000., aa(0.15, 0.02)},   {"PbPb_2.76TeV", 1900., aa(0.145, 0.017)}, {"XeXe_5.44TeV", 1500., aa(0.155, 0.021)},
      {"pPb_8.16TeV", 110., pPb(1., 175.)},   {"pPb_5TeV", 110., pPb(1., 156.)},          {"pp_13TeV", 75., pp(1.)},
      {"pp_8TeV", 65., pp(0.98)},             {"pp_7TeV", 60., pp(0.97)},                 {"pp_5TeV", 55., pp(0.95)},
      {"pp_2.76TeV", 45., pp(0.92)}};
    for (const auto& system : systems) {
      TGraphErrors meanPt, syst;
      for (double n = 1.; n <= system.maxNch; n = (n < 100.) ? n + 1. : std::round(n * 1.02)) {
        const double error = 0.001 + 0.0004 * std::log(n);  // fewer events at the highest multiplicities
        const double value = system.meanPt(n) + random.Gaus(0., 0.3 * error);
        meanPt.AddPointError(n, value, 0., error);
        syst.AddPointError(n, value, 0., 0.012 * value);
      }
      meanPt.Write(system.name);
      syst.Write(Form("%s_syst", system.name));
    }
  }
  {  // charged particles in Pb-Pb 30-40% around the second-order event plane, angle phi - Psi2 against pT: in each pT ring the yield
    // relative to its mean, 1 + 2 v2(pT) cos(2 (phi - Psi2)) with v2 rising to about 0.2 at 3 GeV/c (more events at low pT)
    TRandom3 ringRandom(32);  // an own generator keeps the data above unchanged
    file.cd("flow");
    auto v2 = [](double pt) { return 0.21 * pt * pt / (pt * pt + 1.1) * (1. - 0.06 * pt); };
    TH2D map("azimuthalMap", "", 36, 0., TMath::TwoPi(), 16, 0., 4.);
    map.GetXaxis()->SetTitle("#varphi - #Psi_{2}");
    map.GetYaxis()->SetTitle("#it{p}_{T} (GeV/#it{c})");
    for (int ring = 1; ring <= map.GetNbinsY(); ++ring) {
      const double pt = map.GetYaxis()->GetBinCenter(ring);
      const double perBin = 4.e7 * std::exp(-1.6 * pt) / map.GetNbinsX();
      for (int bin = 1; bin <= map.GetNbinsX(); ++bin) {
        const double phi = map.GetXaxis()->GetBinCenter(bin);
        const double counts = ringRandom.Poisson(perBin * (1. + 2. * v2(pt) * std::cos(2. * phi)));
        map.SetBinContent(bin, ring, counts / perBin);
        map.SetBinError(bin, ring, std::sqrt(counts) / perBin);
      }
    }
    map.Write();
  }
}

// beta decay: the tritium spectrum, its Kurie plot and the endpoint region for three neutrino masses, and 64Cu decaying both ways
void WriteNuclear()
{
  TFile file((kFolder + "nuclear.root").data(), "RECREATE");
  TRandom3 random(21);
  constexpr double kElectron = 510.999, kAlpha = 1. / 137.036;  // keV
  // allowed spectrum: Fermi function (Coulomb attraction of the electron, repulsion of the positron) x p E (Q - T)^2
  auto spectrum = [&](double t, double q, double zDaughter, bool positron, double neutrinoMass = 0.) {
    if (t <= 0. || t >= q - neutrinoMass) return 0.;
    const double e = t + kElectron, p = std::sqrt(e * e - kElectron * kElectron);
    const double eta = (positron ? -1. : 1.) * zDaughter * kAlpha * e / p;
    const double fermi = 2. * TMath::Pi() * eta / (1. - std::exp(-2. * TMath::Pi() * eta));
    const double nu = q - t;
    return fermi * p * e * nu * std::sqrt(nu * nu - neutrinoMass * neutrinoMass);
  };
  file.mkdir("betaDecay")->cd();
  {  // tritium: 3H -> 3He e- anti-nu, Q = 18.574 keV
    constexpr double q = 18.574;
    TH1D tritium("tritium", "", 190, 0., 19.);
    tritium.GetXaxis()->SetTitle("electron kinetic energy (keV)");
    tritium.GetYaxis()->SetTitle("counts per 100 eV");
    double norm = 0.;
    for (int bin = 1; bin <= tritium.GetNbinsX(); ++bin) norm += spectrum(tritium.GetBinCenter(bin), q, 2., false);
    TGraphErrors kurie;
    for (int bin = 1; bin <= tritium.GetNbinsX(); ++bin) {
      const double t = tritium.GetBinCenter(bin);
      const double counts = random.Poisson(2.e6 * spectrum(t, q, 2., false) / norm);
      tritium.SetBinContent(bin, counts);
      tritium.SetBinError(bin, std::sqrt(std::max(counts, 1.)));
      if (counts < 10.) continue;
      // Kurie plot: sqrt(N / (F p E)) is a straight line through the endpoint (in units of its value at T = 0)
      const double e = t + kElectron, p = std::sqrt(e * e - kElectron * kElectron), eta = 2. * kAlpha * e / p;
      const double k = std::sqrt(counts / (2. * TMath::Pi() * eta / (1. - std::exp(-2. * TMath::Pi() * eta)) * p * e) * norm / 2.e6) / q;
      kurie.AddPointError(t, k, 0., 0.5 * k / std::sqrt(counts));
    }
    tritium.Write();
    kurie.Write("kurie");
    TF1 line("kurieFit", "pol1", 1., 18.);
    const auto result = kurie.Fit(&line, "Q0NS");
    const double a = line.GetParameter(0), b = line.GetParameter(1);
    const double endpoint = -a / b;
    const double error = std::sqrt(std::pow(line.GetParError(0) / b, 2.) + std::pow(a * line.GetParError(1) / (b * b), 2.) - 2. * a / (b * b * b) * result->CovMatrix(0, 1));
    line.SetTitle(Form("#it{Q} = (%.3f #pm %.3f) keV", endpoint, error));
    line.SetRange(0., 19.);
    line.Write();
    // the last eV before the endpoint E0: the shape (E0 - E)^2 sqrt(1 - m^2 / (E0 - E)^2) for three neutrino masses
    for (const auto& [name, mass] : std::vector<std::pair<const char*, double>>{{"endpoint_0eV", 0.}, {"endpoint_05eV", 0.5}, {"endpoint_1eV", 1.}}) {
      TF1 shape(name, "(x<0)*x*x*sqrt(TMath::Max(0., 1-[0]*[0]/(x*x)))", -3., 0.5);
      shape.SetParameter(0, mass);
      shape.SetNpx(1000);
      shape.Write();
    }
  }
  {  // 64Cu decays by beta- (to 64Zn, Q = 579 keV) and by beta+ (to 64Ni, Q = 653 keV): the Coulomb field of the nucleus slows
    // the electrons and pushes the positrons out; both spectra normalised to one decay
    for (const auto& [name, q, z, positron] : std::vector<std::tuple<const char*, double, double, bool>>{{"cu64_betaMinus", 579., 30., false}, {"cu64_betaPlus", 653., 28., true}}) {
      TGraph shape;
      double norm = 0.;
      for (int i = 1; i <= 700; ++i) norm += spectrum(i, q, z, positron);
      for (int i = 0; i <= 700; ++i) shape.AddPoint(i, spectrum(i, q, z, positron) / norm * 1000.);  // per MeV
      shape.Write(name);
    }
  }
}

// reactor antineutrinos: survival probability against L/E and the allowed region of the oscillation parameters
void WriteNeutrino()
{
  TFile file((kFolder + "neutrino.root").data(), "RECREATE");
  TRandom3 random(22);
  // P(anti-nu_e survives) = 1 - sin^2(2 theta) sin^2(1.267 dm^2 L / E), L/E in km/MeV, dm^2 in eV^2, averaged over the spread
  // of the reactor distances and the energy resolution (12% in L/E)
  auto survival = [](double loe, double sin2, double dm2) {
    constexpr int kSteps = 100;
    double sum = 0.;
    for (int k = 0; k < kSteps; ++k) {
      const double x = loe * (1. + 0.12 * TMath::NormQuantile((k + 0.5) / kSteps));
      sum += 1. - sin2 * std::pow(std::sin(1267. * dm2 * x), 2.);
    }
    return sum / kSteps;
  };
  constexpr double kSin2 = 0.85, kDm2 = 7.5e-5;
  std::vector<double> centres, values, errors;
  TGraphErrors data;
  for (double loe = 20.; loe <= 100.; loe += 5.) {
    const double error = 0.035 + 0.0004 * loe;
    const double value = survival(loe, kSin2, kDm2) + random.Gaus(0., error);
    data.AddPointError(loe, value, 2.5, error);
    centres.push_back(loe);
    values.push_back(value);
    errors.push_back(error);
  }
  data.Write("survival");
  // chi2 on a grid of the parameters, as Delta chi2 to the minimum
  TH2D chi2("deltaChi2", "", 100, 0.5, 1., 100, 6., 9.);
  chi2.GetXaxis()->SetTitle("sin^{2}2#theta_{12}");
  chi2.GetYaxis()->SetTitle("#Delta#it{m}^{2}_{21} (10^{-5} eV^{2})");
  chi2.GetZaxis()->SetTitle("#Delta#chi^{2}");
  double best = 1e30, bestSin2 = 0., bestDm2 = 0.;
  for (int ix = 1; ix <= chi2.GetNbinsX(); ++ix) {
    for (int iy = 1; iy <= chi2.GetNbinsY(); ++iy) {
      const double sin2 = chi2.GetXaxis()->GetBinCenter(ix), dm2 = 1e-5 * chi2.GetYaxis()->GetBinCenter(iy);
      double sum = 0.;
      for (size_t i = 0; i < centres.size(); ++i) sum += std::pow((values[i] - survival(centres[i], sin2, dm2)) / errors[i], 2.);
      chi2.SetBinContent(ix, iy, sum);
      if (sum < best) std::tie(best, bestSin2, bestDm2) = std::make_tuple(sum, sin2, dm2);
    }
  }
  for (int ix = 1; ix <= chi2.GetNbinsX(); ++ix) {
    for (int iy = 1; iy <= chi2.GetNbinsY(); ++iy) chi2.SetBinContent(ix, iy, chi2.GetBinContent(ix, iy) - best + 1e-3);  // > 0 for log z
  }
  chi2.Write();
  TGraph bestFit;
  bestFit.AddPoint(bestSin2, 1e5 * bestDm2);
  bestFit.SetTitle(Form("best fit: sin^{2}2#theta = %.2f, #Deltam^{2} = %.2f #times 10^{-5} eV^{2}", bestSin2, 1e5 * bestDm2));
  bestFit.Write("bestFit");
  TGraph expectation;
  for (double loe = 15.; loe <= 105.; loe += 0.25) expectation.AddPoint(loe, survival(loe, bestSin2, bestDm2));
  expectation.Write("expectation");
  // charged-current muon-neutrino cross-section per nucleon (isoscalar target) divided by the energy: quasi-elastic scattering
  // and resonance production dominate below a few GeV, deep-inelastic scattering above, where sigma / E becomes constant;
  // measurements of three experiments in different energy ranges
  file.mkdir("crossSection")->cd();
  {
    TRandom3 measure(25);  // an own generator keeps the data above unchanged
    auto qe = [](double e) { return 0.45 * (1. - std::exp(-std::pow(e / 0.6, 2.))) / e; };  // 10^-38 cm^2 / GeV
    auto res = [](double e) { return (e > 0.25) ? 0.6 * (1. - std::exp(-std::pow((e - 0.25) / 0.8, 2.))) / e : 0.; };
    auto dis = [](double e) { return 0.677 * (1. - std::exp(-std::pow(e / 3., 1.5))); };
    auto total = [&](double e) { return qe(e) + res(e) + dis(e); };
    for (const auto& [name, process] : std::vector<std::pair<const char*, std::function<double(double)>>>{{"qe", qe}, {"res", res}, {"dis", dis}, {"total", total}}) {
      TGraph graph;
      for (int i = 0; i <= 300; ++i) {
        const double e = 0.1 * std::pow(1000., i / 300.);
        graph.AddPoint(e, process(e));
      }
      graph.Write(name);
    }
    struct Experiment {
      const char* name;
      double low, high, error;
      int points;
    };
    for (const auto& [name, low, high, error, points] : {Experiment{"data_A", 0.3, 3., 0.12, 8}, Experiment{"data_B", 2.5, 40., 0.06, 10}, Experiment{"data_C", 20., 100., 0.03, 6}}) {
      TGraphErrors data;
      for (int i = 0; i < points; ++i) {
        const double e = low * std::pow(high / low, (i + 0.5) / points);
        data.AddPointError(e, total(e) * (1. + measure.Gaus(0., error)), 0., total(e) * error);
      }
      data.Write(name);
    }
  }
}

// exclusion limits: dark matter scattering off nuclei, and a search for top squarks in the mass plane
void WriteSearches()
{
  TFile file((kFolder + "searches.root").data(), "RECREATE");
  TRandom3 random(23);
  file.mkdir("darkMatter")->cd();
  {  // 90% CL upper limits on the spin-independent WIMP-nucleon cross-section of three experiments: the reach falls with
    // fewer target nuclei per heavy WIMP at high mass, and with the energy threshold at low mass; the expected limit of the
    // newest one with its 1 and 2 sigma bands, and the neutrino fog where solar and atmospheric neutrinos look alike
    auto reach = [](double m, double minimum, double best, double threshold) {
      return minimum * 0.5 * (m / best + best / m) * std::exp(std::pow(threshold / m, 3.));
    };
    // slow wiggles of an observed limit around its expectation (under- and overfluctuations of the background)
    auto wiggles = [&random]() {
      std::array<double, 6> phases{};
      for (auto& phase : phases) phase = random.Uniform(2. * TMath::Pi());
      return [phases](double m) {
        const double l = std::log(m);
        return std::exp(0.12 * std::sin(1.7 * l + phases[0]) + 0.08 * std::sin(3.1 * l + phases[1]) + 0.05 * std::sin(5.3 * l + phases[2]));
      };
    };
    struct Experiment {
      const char* name;
      double low, minimum, best, threshold, high;
    };
    for (const auto& [name, low, minimum, best, threshold, high] :
         {Experiment{"limit_A", 6., 2.e-47, 36., 9., 1e4}, Experiment{"limit_B", 6., 8.e-47, 30., 8., 1e4}, Experiment{"limit_C", 1.5, 3.e-45, 6., 1.5, 30.}}) {
      const auto wiggle = wiggles();
      TGraph limit;
      for (int i = 0; i <= 300; ++i) {
        const double m = low * std::pow(high / low, i / 300.);
        limit.AddPoint(m, reach(m, minimum, best, threshold) * wiggle(m));
      }
      limit.Write(name);
    }
    TGraphAsymmErrors band1, band2, fog;
    for (int i = 0; i <= 300; ++i) {
      const double m = 6. * std::pow(1e4 / 6., i / 300.);
      const double median = reach(m, 2.e-47, 36., 9.) * 1.1;
      band1.AddPointError(m, median, 0., 0., median * (1. - 0.6), median * (1.7 - 1.));
      band2.AddPointError(m, median, 0., 0., median * (1. - 0.35), median * (2.8 - 1.));
    }
    for (int i = 0; i <= 300; ++i) {
      const double m = 1. * std::pow(1e4, i / 300.);
      const double solar = 3e-45 * std::exp(-0.5 * std::pow(std::log(m / 5.5) / 0.3, 2.));                // 8B neutrinos
      const double floor = 1.5e-49 * std::pow(m / 100., 0.85) + 2e-49 * std::pow(20. / m, 2.) + 2e-50;  // atmospheric, DSNB
      const double top = solar + floor;
      fog.AddPointError(m, top, 0., 0., top - 1e-60, 0.);  // a band from the boundary down to (almost) zero
    }
    band1.Write("expected_A_1sigma");
    band2.Write("expected_A_2sigma");
    fog.Write("neutrinoFog");
  }
  file.mkdir("stop")->cd();
  {  // pair production of top squarks, each decaying to a top quark and the lightest neutralino: observed 95% CL upper limit on
    // the cross-section in the mass plane, and the excluded region where it is below the theory cross-section (observed with
    // the +-1 sigma theory uncertainty, expected with its +-1 sigma experimental band); the sensitivity drops towards the
    // kinematic limit m(stop) = m(top) + m(neutralino), where the neutralinos take little momentum
    auto theory = [](double mStop) { return 10. * std::exp(-(mStop - 200.) / 130.); };  // pb
    auto expected = [](double mStop, double mLsp) {
      const double dm = mStop - mLsp;
      return 3.5e-3 * (1. + std::pow(400. / dm, 3.)) * (1. + 0.0004 * (mStop - 200.));
    };
    std::array<double, 3> phases{};
    for (auto& phase : phases) phase = random.Uniform(2. * TMath::Pi());
    auto observed = [&](double mStop, double mLsp) {
      return expected(mStop, mLsp) * std::exp(0.15 * std::sin(mStop / 140. + phases[0]) + 0.1 * std::sin(mLsp / 90. + phases[1]) + 0.05 * std::sin((mStop + mLsp) / 60. + phases[2]));
    };
    TH2D upperLimit("upperLimit", "", 60, 200., 1400., 40, 0., 800.);
    upperLimit.GetXaxis()->SetTitle("#it{m}(#tilde{t}) (GeV)");
    upperLimit.GetYaxis()->SetTitle("#it{m}(#tilde{#chi}^{0}_{1}) (GeV)");
    upperLimit.GetZaxis()->SetTitle("95% CL upper limit on #sigma (pb)");
    for (int ix = 1; ix <= upperLimit.GetNbinsX(); ++ix) {
      for (int iy = 1; iy <= upperLimit.GetNbinsY(); ++iy) {
        const double mStop = upperLimit.GetXaxis()->GetBinCenter(ix), mLsp = upperLimit.GetYaxis()->GetBinCenter(iy);
        if (mStop - mLsp > 173. + 20.) upperLimit.SetBinContent(ix, iy, observed(mStop, mLsp));
      }
    }
    upperLimit.Write();
    // exclusion contour: along rays from a point deep in the excluded region, the distance at which the limit reaches the
    // (scaled) theory cross-section; it ends where it first meets the kinematic limit
    auto contour = [&](const std::function<double(double, double)>& limit, double scale) {
      constexpr double s0 = 250., l0 = 0., kinematic = 193.;
      TGraph graph;
      for (int i = 0; i <= 120; ++i) {
        const double phi = 0.5 * TMath::Pi() * i / 120. * 0.999, c = std::cos(phi), sn = std::sin(phi);
        auto excluded = [&](double r) {
          const double mStop = s0 + r * c, mLsp = l0 + r * sn;
          return mStop - mLsp > kinematic && limit(mStop, mLsp) < scale * theory(mStop);
        };
        double low = 0., high = std::min((1400. - s0) / c, (800. - l0) / std::max(sn, 1e-9));
        if (excluded(high)) {
          low = high;
        } else {
          for (int k = 0; k < 50; ++k) (excluded(0.5 * (low + high)) ? low : high) = 0.5 * (low + high);
        }
        const double mStop = s0 + low * c, mLsp = l0 + low * sn;
        graph.AddPoint(mStop, mLsp);
        if (mStop - mLsp < kinematic + 1.) break;
      }
      return graph;
    };
    contour(observed, 1.).Write("observed");
    contour(observed, 1.15).Write("observed_theoryUp");
    contour(observed, 0.85).Write("observed_theoryDown");
    contour(expected, 1.).Write("expected");
    contour([&](double s, double l) { return 0.7 * expected(s, l); }, 1.).Write("expected_up");
    contour([&](double s, double l) { return 1.4 * expected(s, l); }, 1.).Write("expected_down");
  }
  file.mkdir("dijet")->cd();
  {  // the dijet mass spectrum of a resonance search: the standard four-parameter fit to the falling spectrum, the significance of
    // each bin's deviation from it (the bump hunt), and the shape an excited quark of 5 TeV would add (not in the data)
    TRandom3 dijetRandom(26);  // an own generator keeps the data above unchanged
    constexpr double kSqrtS = 13.6;  // TeV
    TF1 fit("fit", "[0]*pow(1 - x/[4], [1]) / pow(x/[4], [2] + [3]*log(x/[4]))", 1.5, 8.);  // events / TeV, x in TeV
    fit.SetParameters(30., 10., 5.5, 0.1, kSqrtS);
    fit.FixParameter(4, kSqrtS);
    // bins about as wide as the mass resolution (5%)
    std::vector<double> edges{1.5};
    while (edges.back() < 8.) edges.push_back(edges.back() * 1.05);
    TH1D spectrum("spectrum", "", edges.size() - 1, edges.data());
    spectrum.GetXaxis()->SetTitle("#it{m}_{jj} (TeV)");
    spectrum.GetYaxis()->SetTitle("d#it{N}/d#it{m}_{jj} (TeV^{-1})");
    for (int i = 1; i <= spectrum.GetNbinsX(); ++i) {
      const double counts = dijetRandom.Poisson(fit.Integral(spectrum.GetBinLowEdge(i), spectrum.GetBinLowEdge(i + 1)));
      spectrum.SetBinContent(i, counts / spectrum.GetBinWidth(i));
      spectrum.SetBinError(i, std::sqrt(counts) / spectrum.GetBinWidth(i));
    }
    spectrum.Fit(&fit, "QN0", "", 1.5, edges.back());
    fit.SetNpx(500);
    fit.SetTitle(Form("fit, #chi^{2}/ndf = %.1f/%d", fit.GetChisquare(), fit.GetNDF()));
    spectrum.Write();
    fit.Write("fit");
    TH1D significance("significance", "", edges.size() - 1, edges.data());
    significance.GetXaxis()->SetTitle("#it{m}_{jj} (TeV)");
    significance.GetYaxis()->SetTitle("significance");
    for (int i = 1; i <= spectrum.GetNbinsX(); ++i) {
      const double width = spectrum.GetBinWidth(i), counts = spectrum.GetBinContent(i) * width;
      const double expected = fit.Integral(spectrum.GetBinLowEdge(i), spectrum.GetBinLowEdge(i + 1));
      if (counts > 0.) significance.SetBinContent(i, (counts - expected) / std::sqrt(expected));
    }
    significance.Write();
    // excited quarks of 3 and 5 TeV at about the sensitivity of the search (Gaussian peaks, 7% resolution): the fit plus each
    // signal over three sigma of the peak (sigPlusBkg_<mass>TeV), and the significance each would give in each bin (significance_<mass>TeV)
    for (const auto& [mass, events] : std::vector<std::pair<int, double>>{{3, 450.}, {5, 35.}}) {
      const double sigma = 0.07 * mass;
      TGraph sigPlusBkg;
      for (int i = 0; i <= 300; ++i) {
        const double x = mass - 3. * sigma + i * 6. * sigma / 300.;
        sigPlusBkg.AddPoint(x, fit.Eval(x) + events * TMath::Gaus(x, mass, sigma, true));
      }
      sigPlusBkg.Write(Form("sigPlusBkg_%dTeV", mass));
      TH1D expectedSignificance(Form("significance_%dTeV", mass), "", edges.size() - 1, edges.data());
      for (int i = 1; i <= spectrum.GetNbinsX(); ++i) {
        const double low = spectrum.GetBinLowEdge(i), high = spectrum.GetBinLowEdge(i + 1);
        const double signal = events * (ROOT::Math::normal_cdf(high, sigma, mass) - ROOT::Math::normal_cdf(low, sigma, mass));
        expectedSignificance.SetBinContent(i, signal / std::sqrt(fit.Integral(low, high)));
      }
      expectedSignificance.Write();
    }
  }
}

// neutron stars: equations of state and the mass-radius relations they give (Tolman-Oppenheimer-Volkoff equations), measured
// masses and radii, and a binary neutron-star merger: gravitational waves and the kilonova
void WriteNeutronStars()
{
  TFile file((kFolder + "neutronstars.root").data(), "RECREATE");
  TRandom3 random(24);
  file.mkdir("structure")->cd();
  {  // polytropes p = K rho^Gamma (rest-mass density rho, energy density eps = rho + p / (Gamma - 1)), in units G = c = M_sun = 1,
    // integrated outwards from the centre with fourth-order Runge-Kutta steps until the pressure vanishes
    constexpr double kLength = 1.4766;    // km per unit
    constexpr double kEnergy = 3.4664e5;  // MeV/fm^3 per unit
    struct Eos {
      const char* name;
      double gamma, k;
    };
    for (const Eos& model : {Eos{"soft", 2.75, 1.5e4}, Eos{"medium", 3., 1.14e5}, Eos{"stiff", 3., 2.2e5}}) {
      const double gamma = model.gamma, k = model.k;  // plain variables: lambdas cannot capture structured bindings in C++17
      auto energy = [&](double p) { return std::pow(p / k, 1. / gamma) + p / (gamma - 1.); };
      TGraph eos;
      for (int i = 0; i <= 100; ++i) {
        const double rho = 2e-4 * std::pow(15., i / 100.);
        eos.AddPoint(kEnergy * (rho + k * std::pow(rho, gamma) / (gamma - 1.)), kEnergy * k * std::pow(rho, gamma));
      }
      eos.Write(Form("eos_%s", model.name));
      TGraph massRadius;
      double previous = 0.;
      for (int i = 0; i <= 80; ++i) {
        const double rhoCentre = 1e-4 * std::pow(60., i / 80.);
        auto derivatives = [&](double r, double m, double p) {
          const double e = energy(std::max(p, 0.));
          return std::make_pair(4. * TMath::Pi() * r * r * e, -(e + p) * (m + 4. * TMath::Pi() * r * r * r * p) / (r * (r - 2. * m)));
        };
        double r = 1e-6, m = 0., p = k * std::pow(rhoCentre, gamma);
        constexpr double dr = 2e-3;
        while (true) {
          const auto k1 = derivatives(r, m, p);
          const auto k2 = derivatives(r + 0.5 * dr, m + 0.5 * dr * k1.first, p + 0.5 * dr * k1.second);
          const auto k3 = derivatives(r + 0.5 * dr, m + 0.5 * dr * k2.first, p + 0.5 * dr * k2.second);
          const auto k4 = derivatives(r + dr, m + dr * k3.first, p + dr * k3.second);
          const double pNext = p + dr / 6. * (k1.second + 2. * k2.second + 2. * k3.second + k4.second);
          if (pNext <= 0.) break;
          m += dr / 6. * (k1.first + 2. * k2.first + 2. * k3.first + k4.first);
          p = pNext;
          r += dr;
        }
        if (m < previous) break;  // beyond the maximum mass the stars are unstable
        previous = m;
        massRadius.AddPoint(kLength * r, m);
      }
      massRadius.Write(Form("massRadius_%s", model.name));
    }
  }
  {  // measurements: the mass of the pulsar J0740+6620 (Shapiro delay) as a band over all radii, and the 68% regions of mass and
    // radius from X-ray pulse profiles (NICER) of J0030+0451 and J0740+6620 as ellipses
    TGraphAsymmErrors pulsar;
    for (const double r : {6., 18.}) pulsar.AddPointError(r, 2.08, 0., 0., 0.07, 0.07);
    pulsar.Write("pulsar_J0740");
    for (const auto& [name, r0, m0, sr, sm] : std::vector<std::tuple<const char*, double, double, double, double>>{{"nicer_J0030", 12.7, 1.44, 1.1, 0.15}, {"nicer_J0740", 12.4, 2.07, 1.1, 0.07}}) {
      TGraph ellipse;
      constexpr double rho = 0.6;  // correlation of mass and radius
      for (int i = 0; i <= 100; ++i) {
        const double t = 2. * TMath::Pi() * i / 100., scale = std::sqrt(2.3);  // 68% for two parameters
        ellipse.AddPoint(r0 + scale * sr * std::cos(t), m0 + scale * sm * (rho * std::cos(t) + std::sqrt(1. - rho * rho) * std::sin(t)));
      }
      ellipse.Write(name);
    }
  }
  file.mkdir("merger")->cd();
  {  // the last tenth of a second of the inspiral (and half a second in the time-frequency map) of two neutron stars (chirp mass 1.19 M_sun) in a detector: whitened strain with
    // noise, the template, and the time-frequency map in which the signal sweeps up in frequency
    constexpr double kChirp = 1.188 * 4.925e-6;  // G M_c / c^3 in s
    auto frequency = [](double tau) { return std::pow(5. / 256. / tau, 0.375) * std::pow(kChirp, -0.625) / TMath::Pi(); };
    auto phase = [](double tau) { return -2. * std::pow(tau / (5. * kChirp), 0.625); };
    constexpr double kMerger = 1500.;  // Hz, the signal ends when the stars touch
    const double tauMerger = 5. / 256. * std::pow(TMath::Pi() * kMerger, -8. / 3.) * std::pow(kChirp, -5. / 3.);
    auto signal = [&](double t) {  // t = 0 at the merger
      if (t > 0.) return 0.;        // after the merger nothing (the remnant rings above 2 kHz)
      const double tau = tauMerger - t;
      return 0.5 * std::pow(frequency(tau) / 300., 2. / 3.) * std::cos(phase(tau));  // amplitude grows as f^(2/3)
    };
    TGraph strain, model;
    for (int i = 0; i <= 700; ++i) {
      const double t = -0.15 + i / 4096.;
      strain.AddPoint(t, signal(t) + random.Gaus(0., 0.35));
      model.AddPoint(t, signal(t));
    }
    strain.Write("strain");
    model.Write("template");
    const auto bins = LogBins(64, 30., 2000.);
    TH2D map("spectrogram", "", 220, -0.5, 0.05, 64, bins.data());
    map.GetXaxis()->SetTitle("time from merger (s)");
    map.GetYaxis()->SetTitle("frequency (Hz)");
    map.GetZaxis()->SetTitle("normalised energy");
    for (int ix = 1; ix <= map.GetNbinsX(); ++ix) {
      const double t = map.GetXaxis()->GetBinCenter(ix), tau = tauMerger - t;
      for (int iy = 1; iy <= map.GetNbinsY(); ++iy) {
        double energy = random.Exp(1.);
        if (t <= 0.) {
          const double f = frequency(tau), f0 = map.GetYaxis()->GetBinCenter(iy);
          energy += std::min(25., 3. * std::pow(f / 50., 0.7)) * std::exp(-0.5 * std::pow(std::log(f0 / f) / 0.12, 2.));
        }
        map.SetBinContent(ix, iy, energy);
      }
    }
    map.Write();
  }
  {  // the kilonova: bolometric luminosity of the radioactive ejecta, a fast blue (lanthanide-poor) and a slow red component
    const char* blue = "60*pow(x,-1.3)*(1-exp(-pow(x/0.4,2)))";
    const char* red = "60*pow(x,-1.1)*(1-exp(-pow(x/2.,2)))";
    TF1 fBlue("model_blue", blue, 0.2, 20.), fRed("model_red", red, 0.2, 20.), fTotal("model_total", Form("%s + %s", blue, red), 0.2, 20.);
    for (TF1* f : {&fBlue, &fRed, &fTotal}) {
      f->SetNpx(500);
      f->Write();
    }
    TGraphErrors luminosity;
    for (const double t : {0.5, 0.75, 1., 1.5, 2., 3., 4., 5., 6., 7., 8., 10., 12., 14.}) {
      const double value = fTotal.Eval(t) * random.Gaus(1., 0.08);
      luminosity.AddPointError(t, value, 0., 0.1 * value);
    }
    luminosity.Write("bolometric");
  }
}

// two-particle correlations and femtoscopy, added to heavyion.root
void WriteCorrelations()
{
  TFile file((kFolder + "heavyion.root").data(), "UPDATE");
  TRandom3 random(25);
  file.mkdir("correlations")->cd();
  {  // per-trigger pair yield against Delta phi and Delta eta in high-multiplicity collisions, divided by mixed events: the jet
    // peak at the origin, the away-side ridge at pi, and the near-side ridge, long-range in Delta eta (the flow harmonics V_nDelta)
    TH2D ridge("ridge", "", 36, -0.5 * TMath::Pi(), 1.5 * TMath::Pi(), 32, -4., 4.);
    ridge.GetXaxis()->SetTitle("#Delta#varphi (rad)");
    ridge.GetYaxis()->SetTitle("#Delta#eta");
    ridge.GetZaxis()->SetTitle("pairs per trigger (a.u.)");
    for (int ix = 1; ix <= ridge.GetNbinsX(); ++ix) {
      for (int iy = 1; iy <= ridge.GetNbinsY(); ++iy) {
        const double dphi = ridge.GetXaxis()->GetBinCenter(ix), deta = ridge.GetYaxis()->GetBinCenter(iy);
        const double flow = 1. + 2. * 0.004 * std::cos(2. * dphi) + 2. * 0.0012 * std::cos(3. * dphi);
        const double jet = 0.15 * std::exp(-0.5 * (dphi * dphi / (0.25 * 0.25) + deta * deta / (0.35 * 0.35)));
        const double awaySide = 0.012 * std::exp(-0.5 * std::pow((dphi - TMath::Pi()) / 0.7, 2.));
        const double value = flow + jet + awaySide + random.Gaus(0., 0.0008);
        ridge.SetBinContent(ix, iy, value);
        ridge.SetBinError(ix, iy, 0.0008);
      }
    }
    ridge.Write();
    // the same in lower multiplicity classes (own random numbers, so the data above stays as it is): the jet peak per trigger
    // stays, the long-range near-side ridge (the flow harmonics) fades out towards low multiplicity
    TRandom3 classRandom(26);
    for (const auto& [name, v2, v3] : {std::make_tuple("ridge_lowMult", 0.0008, 0.0002), std::make_tuple("ridge_midMult", 0.0024, 0.0007)}) {
      TH2D classRidge(ridge);
      classRidge.SetName(name);
      for (int ix = 1; ix <= classRidge.GetNbinsX(); ++ix) {
        for (int iy = 1; iy <= classRidge.GetNbinsY(); ++iy) {
          const double dphi = classRidge.GetXaxis()->GetBinCenter(ix), deta = classRidge.GetYaxis()->GetBinCenter(iy);
          const double flow = 1. + 2. * v2 * std::cos(2. * dphi) + 2. * v3 * std::cos(3. * dphi);
          const double jet = 0.15 * std::exp(-0.5 * (dphi * dphi / (0.25 * 0.25) + deta * deta / (0.35 * 0.35)));
          const double awaySide = 0.012 * std::exp(-0.5 * std::pow((dphi - TMath::Pi()) / 0.7, 2.));
          classRidge.SetBinContent(ix, iy, flow + jet + awaySide + classRandom.Gaus(0., 0.0008));
        }
      }
      classRidge.Write();
    }
    // the long-range part (2 < Delta eta < 4) projected on Delta phi, as ProjectX(2, 4) does, with a Fourier fit
    std::unique_ptr<TH1D> projection(ridge.ProjectionX("longRange", ridge.GetYaxis()->FindBin(2.001), ridge.GetYaxis()->FindBin(3.999)));
    projection->SetDirectory(nullptr);
    TF1 fourier("fourier_longRange", "[0]*(1 + 2*[1]*cos(x) + 2*[2]*cos(2*x) + 2*[3]*cos(3*x))", -0.5 * TMath::Pi(), 1.5 * TMath::Pi());
    fourier.SetParameters(projection->GetMean(2), 0., 0.004, 0.001);
    projection->Fit(&fourier, "Q0N");
    fourier.SetTitle(Form("Fourier fit, #it{V}_{2#Delta} = (%.2f #pm %.2f) #times 10^{-3}", 1e3 * fourier.GetParameter(2), 1e3 * fourier.GetParError(2)));
    fourier.SetNpx(300);
    fourier.Write();
  }
  file.mkdir("femtoscopy")->cd();
  {  // correlation function of identical pions against q_inv: Bose-Einstein enhancement 1 + exp(-R^2 q^2), its width measuring
    // the size of the source, with the Coulomb repulsion (Gamow factor) at small q and the purity lambda (Bowler-Sinyukov)
    const char* formula = "[0]*((1-[1]) + [1]*0.0064013/x/(exp(0.0064013/x)-1)*(1+exp(-[2]*[2]*x*x/0.038930)))";  // q in GeV, R in fm
    for (const auto& [centrality, radius] : std::vector<std::pair<const char*, double>>{{"0-5", 8.}, {"20-30", 6.}, {"50-60", 4.}}) {
      TF1 truth("truth", formula, 0.002, 0.2);
      truth.SetParameters(1., 0.4, radius);
      TGraphErrors cf;
      for (double q = 0.005; q < 0.2; q += 0.004) {
        const double error = 0.004 + 0.02 * std::exp(-q / 0.01);
        cf.AddPointError(q, truth.Eval(q) + random.Gaus(0., error), 0.002, error);
      }
      cf.Write(Form("cf_%s", centrality));
      TF1 fit(Form("fit_%s", centrality), formula, 0.003, 0.2);
      fit.SetParameters(1., 0.5, 5.);
      cf.Fit(&fit, "Q0N");
      fit.SetTitle(Form("#it{R} = %.1f #pm %.1f fm", fit.GetParameter(2), fit.GetParError(2)));
      fit.SetNpx(400);
      fit.Write();
    }
  }
  {  // photon pairs in central Pb-Pb collisions: most photons come from pi0 decays, so the Bose-Einstein enhancement of the direct
    // photons is diluted to lambda = 1/2 (N_direct / N_all)^2, a few 10^-3 (1/2: the two polarisations of a photon); the two photons
    // of one pi0 have q_inv = m_pi0, a peak widened by the energy resolution; same-event over mixed-event pairs, whose number grows
    // as q^2, so the errors are largest where the signal is; the fit of the enhancement at small q gives the radius
    constexpr double kLambda = 0.0045, kRadius = 6.;  // fm
    TH1D cf("photons_cf", "", 100, 0., 0.2);
    for (int bin = 1; bin <= cf.GetNbinsX(); ++bin) {
      const double q = cf.GetBinCenter(bin);
      const double truth = 1. + kLambda * std::exp(-kRadius * kRadius * q * q / 0.038930) + 0.12 * std::exp(-0.5 * std::pow((q - 0.135) / 0.008, 2.));
      const double error = std::sqrt(2. * truth / (6e7 * std::pow(q / 0.2, 2.)));  // same- and mixed-event pairs
      cf.SetBinContent(bin, truth + random.Gaus(0., error));
      cf.SetBinError(bin, error);
    }
    cf.Write();
    TF1 fit("photons_fit", "[0]*(1 + [1]*exp(-[2]*[2]*x*x/0.038930))", 0., 0.09);  // q in GeV, R in fm
    fit.SetParameters(1., 0.003, 5.);
    cf.Fit(&fit, "Q0NR");
    fit.SetTitle(Form("#it{R}_{inv} = %.1f #pm %.1f fm, #lambda = (%.1f #pm %.1f) #times 10^{-3}", fit.GetParameter(2), fit.GetParError(2), 1e3 * fit.GetParameter(1), 1e3 * fit.GetParError(1)));
    fit.SetNpx(400);
    fit.Write();
  }
}

// biophysics: protein backbone angles, stretching DNA, single-molecule FRET, enzyme kinetics and a single ion channel
void WriteBiophysics()
{
  TFile file((kFolder + "biophysics.root").data(), "RECREATE");
  TRandom3 random(26);
  {  // backbone dihedral angles of the residues of many protein structures (Ramachandran plot): right-handed alpha helix,
    // beta sheet, polyproline II and the rare left-handed helix
    TTree tree("dihedrals", "backbone dihedral angles");
    float phi{}, psi{};
    tree.Branch("phi", &phi);
    tree.Branch("psi", &psi);
    struct Region {
      double weight, phi, psi, sigmaPhi, sigmaPsi, rho;
    };
    const std::vector<Region> regions = {{0.5, -63., -43., 10., 11., -0.4}, {0.3, -120., 130., 20., 18., -0.3}, {0.12, -70., 145., 9., 12., 0.}, {0.04, 60., 45., 9., 10., 0.}};
    auto wrap = [](double angle) { return angle - 360. * std::floor((angle + 180.) / 360.); };
    for (int i = 0; i < 40000; ++i) {
      double pick = random.Uniform();
      const Region* region = nullptr;
      for (const auto& candidate : regions) {
        if (pick < candidate.weight) {
          region = &candidate;
          break;
        }
        pick -= candidate.weight;
      }
      if (!region) {  // the rest anywhere
        phi = static_cast<float>(random.Uniform(-180., 180.));
        psi = static_cast<float>(random.Uniform(-180., 180.));
      } else {
        const double u = random.Gaus(), v = random.Gaus();
        phi = static_cast<float>(wrap(region->phi + region->sigmaPhi * u));
        psi = static_cast<float>(wrap(region->psi + region->sigmaPsi * (region->rho * u + std::sqrt(1. - region->rho * region->rho) * v)));
      }
      tree.Fill();
    }
    tree.Write();
  }
  {  // force against extension of lambda-DNA (contour length 16.4 um) in optical tweezers: entropic elasticity of a worm-like
    // chain (persistence length 50 nm, stretch modulus 1000 pN), the overstretching plateau at 65 pN, then single strands
    constexpr double kLength = 16.4, kThermal = 4.11 / 50.;  // um, kT / P in pN
    auto wlc = [](double z) { return kThermal * (0.25 / std::pow(1. - z, 2.) - 0.25 + z); };  // Marko-Siggia, z = extension / L
    auto extension = [&](double force) {  // inverts the worm-like chain and adds the elastic stretch
      double low = 0., high = 0.999999;
      for (int k = 0; k < 60; ++k) (wlc(0.5 * (low + high)) < force ? low : high) = 0.5 * (low + high);
      return kLength * (low + force / 1000.);
    };
    TGraphErrors measured;
    TGraph model;
    for (int i = 0; i <= 40; ++i) {
      const double force = 0.05 * std::pow(64.5 / 0.05, i / 40.);
      const double error = 0.02 * force + 0.05;
      measured.AddPointError(extension(force) * random.Gaus(1., 0.004), force + random.Gaus(0., error), 0., error);
    }
    for (int i = 1; i <= 25; ++i) {  // the plateau, then the stiffer single strands
      const double x = extension(65.) + i * (1.72 * kLength - extension(65.)) / 25.;
      const double force = 65. + 2. * (x / kLength - 1.05);
      measured.AddPointError(x, force + random.Gaus(0., 0.8), 0., 1.3);
    }
    for (int i = 1; i <= 8; ++i) {
      const double x = 1.72 * kLength + 0.3 * i;
      const double force = 66.5 + 3. * i * i * 0.5;
      measured.AddPointError(x, force + random.Gaus(0., 1.), 0., 1.8);
    }
    for (int i = 0; i <= 300; ++i) {
      const double force = 0.03 * std::pow(70. / 0.03, i / 300.);
      model.AddPoint(extension(force), force);
    }
    measured.Write("forceExtension");
    model.Write("wormLikeChain");
  }
  {  // single-molecule FRET efficiencies of a protein that folds: donor-only molecules near zero, unfolded and folded states
    TH1D fret("fretEfficiency", "", 50, -0.1, 1.1);
    fret.GetXaxis()->SetTitle("FRET efficiency #it{E}");
    fret.GetYaxis()->SetTitle("molecules");
    for (const auto& [n, mean, sigma] : std::vector<std::tuple<int, double, double>>{{2500, 0.02, 0.05}, {4000, 0.32, 0.09}, {6000, 0.78, 0.06}}) {
      for (int i = 0; i < n; ++i) fret.Fill(random.Gaus(mean, sigma));
    }
    fret.Write();
    TF1 fit("fretFit", "gaus(0) + gaus(3) + gaus(6)", -0.1, 1.1);
    fit.SetParameters(400., 0., 0.05, 400., 0.3, 0.1, 900., 0.8, 0.06);
    fret.Fit(&fit, "Q0N");
    fit.SetNpx(500);
    fit.Write();
    const double folded = fit.GetParameter(6) * fit.GetParameter(8), unfolded = fit.GetParameter(3) * fit.GetParameter(5);
    for (const auto& [name, first, fraction] : std::vector<std::tuple<const char*, int, double>>{{"fretUnfolded", 3, unfolded / (folded + unfolded)}, {"fretFolded", 6, folded / (folded + unfolded)}}) {
      TF1 component(name, "gaus", -0.1, 1.1);
      component.SetParameters(fit.GetParameter(first), fit.GetParameter(first + 1), fit.GetParameter(first + 2));
      component.SetTitle(Form("%.0f%%", 100. * fraction));
      component.SetNpx(500);
      component.Write();
    }
  }
  {  // Michaelis-Menten kinetics: initial rate against substrate concentration, without and with a competitive inhibitor
    // (same maximal rate, larger apparent K_M), fitted with v = V_max [S] / (K_M + [S])
    for (const auto& [name, km] : std::vector<std::pair<const char*, double>>{{"noInhibitor", 25.}, {"inhibitor", 75.}}) {
      TGraphErrors rate;
      for (const double s : {1., 2., 5., 10., 20., 50., 100., 200., 500.}) {
        const double v = 10. * s / (km + s), error = 0.05 * v + 0.05;
        rate.AddPointError(s, v + random.Gaus(0., error), 0., error);
      }
      rate.Write(Form("rate_%s", name));
      TF1 fit(Form("fit_%s", name), "[0]*x/([1]+x)", 0.5, 1000.);
      fit.SetParameters(10., 30.);
      rate.Fit(&fit, "Q0N");
      fit.SetTitle(Form("#it{K}_{M} = (%.0f #pm %.0f) #muM", fit.GetParameter(1), fit.GetParError(1)));
      fit.SetNpx(500);
      fit.Write();
    }
  }
  {  // a single ion channel in a patch-clamp recording: the current jumps between closed (0 pA) and open (-5 pA), with
    // exponentially distributed dwell times; the open times in logarithmic bins (Sigworth-Sine), with the fit of one exponential
    constexpr double kOpen = 4., kClosed = 12.;  // mean dwell times in ms
    TGraph trace;
    bool open = false;
    double next = random.Exp(kClosed);
    for (int i = 0; i <= 3000; ++i) {
      const double t = 0.1 * i;  // 10 kHz sampling
      while (t > next) {
        open = !open;
        next += random.Exp(open ? kOpen : kClosed);
      }
      trace.AddPoint(t, (open ? -5. : 0.) + random.Gaus(0., 0.35));
    }
    trace.Write("current");
    const auto bins = LogBins(40, 0.1, 100.);
    TH1D dwell("openDwellTimes", "", 40, bins.data());
    dwell.GetXaxis()->SetTitle("open time (ms)");
    dwell.GetYaxis()->SetTitle("events per bin");
    for (int i = 0; i < 4000; ++i) dwell.Fill(random.Exp(kOpen));
    dwell.Write();
    const double width = std::log(1000.) / 40.;  // of a bin in ln t
    TF1 fit("fit_openDwellTimes", Form("[0]*x/[1]*exp(-x/[1])*%.6f", width), 0.1, 100.);
    fit.SetParameters(4000., 3.);
    dwell.Fit(&fit, "Q0N");
    fit.SetTitle(Form("#tau_{open} = (%.2f #pm %.2f) ms", fit.GetParameter(1), fit.GetParError(1)));
    fit.SetNpx(500);
    fit.Write();
  }
}

// theory: the running strong coupling, parton distributions, the QCD equation of state from the lattice, chaos in the
// logistic map, and the Ising model near its critical point
void WriteTheory()
{
  TFile file((kFolder + "theory.root").data(), "RECREATE");
  TRandom3 random(27);
  {  // alpha_s(Q) at two loops from alpha_s(m_Z) = 0.1180 +- 0.0009, the number of flavours changing at the quark masses
    auto running = [](double alphaZ, double q) {
      double alpha = alphaZ, t = 2. * std::log(91.1876);
      const double target = 2. * std::log(q);
      constexpr int kSteps = 2000;
      const double dt = (target - t) / kSteps;
      for (int k = 0; k < kSteps; ++k) {
        const double scale = std::exp(0.5 * (t + 0.5 * dt));
        const int nf = scale > 172.6 ? 6 : scale > 4.18 ? 5 : scale > 1.27 ? 4 : 3;
        const double b0 = 11. - 2. / 3. * nf, b1 = 102. - 38. / 3. * nf;
        auto derivative = [&](double a) { return -b0 / (4. * TMath::Pi()) * a * a - b1 / (16. * TMath::Pi() * TMath::Pi()) * a * a * a; };
        const double k1 = derivative(alpha), k2 = derivative(alpha + 0.5 * dt * k1);
        alpha += dt * k2;
        t += dt;
      }
      return alpha;
    };
    TGraphAsymmErrors band;
    for (int i = 0; i <= 200; ++i) {
      const double q = 1.5 * std::pow(2000. / 1.5, i / 200.);
      const double central = running(0.118, q), up = running(0.1189, q), down = running(0.1171, q);
      band.AddPointError(q, central, 0., 0., central - down, up - central);
    }
    band.Write("alphaS");
    // determinations at different scales (shaped like the PDG summary): tau decays, quarkonia, DIS, e+e- event shapes, the Z,
    // top-quark pairs, jets
    TGraphErrors measured;
    for (const auto& [q, error] : std::vector<std::pair<double, double>>{{1.777, 0.015}, {4.7, 0.012}, {10., 0.010}, {22., 0.006}, {35., 0.005}, {91.19, 0.0025}, {173., 0.004}, {300., 0.004}, {600., 0.005}, {1000., 0.006}, {1500., 0.007}}) {
      measured.AddPointError(q, running(0.118, q) + random.Gaus(0., 0.8 * error), 0., error);
    }
    measured.Write("alphaS_measurements");
  }
  {  // parton distributions x f(x) of the proton at Q^2 = 10 GeV^2 with their uncertainty bands (parameterised shapes):
    // valence up and down, gluons and sea quarks (both divided by 10)
    struct Parton {
      const char* name;
      double norm, a, b, scale;
    };
    for (const auto& [name, norm, a, b, scale] : {Parton{"uv", 4.0, 0.75, 3.2, 1.}, Parton{"dv", 2.2, 0.75, 4.2, 1.}, Parton{"g", 1.6, -0.2, 5.5, 0.1}, Parton{"sea", 0.55, -0.22, 7.5, 0.1}}) {
      TGraphAsymmErrors pdf;
      for (int i = 0; i <= 200; ++i) {
        const double x = 1e-4 * std::pow(1e4, i / 200.) * (i == 200 ? 0.9999 : 1.);
        const double value = scale * norm * std::pow(x, a) * std::pow(1. - x, b);
        const double relative = 0.015 + 0.03 * std::max(0., std::log10(1e-2 / x)) + 0.25 * std::pow(x, 2.);  // wider at small and large x
        pdf.AddPointError(x, value, 0., 0., relative * value, relative * value);
      }
      pdf.Write(Form("pdf_%s", name));
    }
  }
  {  // QCD thermodynamics from the lattice (2+1 flavours, continuum extrapolated; the parameterisation of HotQCD 2014):
    // pressure, energy and entropy density over T^4 (T^3) with their bands, rising through the crossover towards the
    // Stefan-Boltzmann limit of free quarks and gluons
    constexpr double tc = 154.;
    auto pressure = [](double temperature) {
      const double t = temperature / tc;
      const double ideal = 95. * TMath::Pi() * TMath::Pi() / 180.;
      const double numerator = ideal - 8.7704 / t + 3.92 / (t * t) + 0.3419 / std::pow(t, 4.);
      const double denominator = 1. - 1.26 / t + 0.8425 / (t * t) - 0.0475 / std::pow(t, 4.);
      return 0.5 * (1. + std::tanh(3.8706 * (t - 0.9761))) * numerator / denominator;
    };
    TGraphAsymmErrors p3, energy, entropy;
    for (int i = 0; i <= 140; ++i) {
      const double temperature = 130. + 2. * i, h = 0.5;
      const double p = pressure(temperature);
      const double anomaly = temperature * (pressure(temperature + h) - pressure(temperature - h)) / (2. * h);  // (eps - 3p) / T^4
      const double e = anomaly + 3. * p, s = e + p;
      const double relative = 0.03 + 0.05 * std::exp(-(temperature - 130.) / 40.);
      p3.AddPointError(temperature, 3. * p, 0., 0., 3. * p * relative, 3. * p * relative);
      energy.AddPointError(temperature, e, 0., 0., e * relative, e * relative);
      entropy.AddPointError(temperature, 0.75 * s, 0., 0., 0.75 * s * relative, 0.75 * s * relative);
    }
    p3.Write("lattice_3p");
    energy.Write("lattice_energy");
    entropy.Write("lattice_entropy");
    TGraphAsymmErrors crossover;  // T_c = (156.5 +- 1.5) MeV as a box spanning the plot
    crossover.AddPointError(156.5, 8., 1.5, 1.5, 8., 8.);
    crossover.Write("crossover");
  }
  {  // the logistic map x -> r x (1 - x): the long-time values for each r (period doubling into chaos, windows of order),
    // and the Lyapunov exponent, positive where the motion is chaotic
    TH2F bifurcation("bifurcation", "", 600, 2.8, 4., 400, 0., 1.);
    bifurcation.GetXaxis()->SetTitle("#it{r}");
    bifurcation.GetYaxis()->SetTitle("#it{x}");
    bifurcation.GetZaxis()->SetTitle("visits");
    for (int ix = 1; ix <= bifurcation.GetNbinsX(); ++ix) {
      for (int sub = 0; sub < 3; ++sub) {
        const double r = bifurcation.GetXaxis()->GetBinLowEdge(ix) + (sub + 0.5) * bifurcation.GetXaxis()->GetBinWidth(ix) / 3.;
        double x = 0.5;
        for (int k = 0; k < 600; ++k) x = r * x * (1. - x);
        for (int k = 0; k < 300; ++k) {
          x = r * x * (1. - x);
          bifurcation.Fill(r, x);
        }
      }
    }
    bifurcation.Write();
    TGraph lyapunov;
    for (int i = 0; i <= 2400; ++i) {
      const double r = 2.8 + 1.2 * i / 2400.;
      double x = 0.3, sum = 0.;  // not from 0.5, whose orbit at r = 4 ends on the fixed point 0
      for (int k = 0; k < 500; ++k) x = r * x * (1. - x);
      for (int k = 0; k < 2000; ++k) {
        x = r * x * (1. - x);
        sum += std::log(std::max(std::abs(r * (1. - 2. * x)), 1e-12));
      }
      lyapunov.AddPoint(r, std::max(sum / 2000., -2.5));
    }
    lyapunov.Write("lyapunov");
  }
  {  // the 2D Ising model in Monte Carlo simulations on L x L lattices (shaped like finite-size scaling with nu = 1): the
    // Binder cumulants of all sizes cross at T_c, the magnetisation approaches Onsager's exact result as L grows
    constexpr double tc = 2.269185;
    for (const int size : {8, 16, 32, 64}) {
      TGraphErrors binder, magnetisation;
      for (double temperature = 2.0; temperature <= 2.601; temperature += 0.025) {
        const double x = (temperature - tc) / tc * size;
        const double u = (2. / 3.) / (1. + 0.0929 * std::exp(x / 0.9)) + 0.03 / size * (1. - std::tanh(x));
        binder.AddPointError(temperature, u + random.Gaus(0., 0.004), 0., 0.004);
      }
      for (double temperature = 1.5; temperature <= 3.501; temperature += 0.05) {
        const double x = (temperature - tc) / tc * size;
        const double exact = (temperature < tc) ? std::pow(1. - std::pow(std::sinh(2. / temperature), -4.), 0.125) : 0.;
        const double m = std::pow(std::pow(exact, 8.) + 0.1 / size * std::exp(-2. * std::max(x, 0.) / 0.8), 0.125);  // L^(-1/8) at T_c
        magnetisation.AddPointError(temperature, m + random.Gaus(0., 0.004), 0., 0.004);
      }
      binder.Write(Form("binder_L%d", size));
      magnetisation.Write(Form("magnetisation_L%d", size));
    }
    TF1 onsager("onsager", "pow(1-pow(sinh(2/x),-4),0.125)", 1.5, 2.2691);
    onsager.SetNpx(1000);
    onsager.Write();
  }
  {  // the Mandelbrot set: points c whose orbit z -> z^2 + c stays bounded; outside, the (smoothed) number of iterations until |z| > 2
    constexpr int kMaxIterations = 500;
    TH2F mandelbrot("mandelbrot", ";Re(#it{c});Im(#it{c});iterations until |#it{z}| > 2", 600, -2.2, 0.8, 600, -1.5, 1.5);
    for (int bx = 1; bx <= mandelbrot.GetNbinsX(); ++bx) {
      for (int by = 1; by <= mandelbrot.GetNbinsY(); ++by) {
        const double cr = mandelbrot.GetXaxis()->GetBinCenter(bx), ci = mandelbrot.GetYaxis()->GetBinCenter(by);
        double zr = 0., zi = 0.;
        int n = 0;
        while (n < kMaxIterations && zr * zr + zi * zi < 256.) {  // escape radius 16 for a smooth count
          const double next = zr * zr - zi * zi + cr;
          zi = 2. * zr * zi + ci;
          zr = next;
          ++n;
        }
        if (n < kMaxIterations) mandelbrot.SetBinContent(bx, by, n + 1. - std::log2(0.5 * std::log(zr * zr + zi * zi)));  // inside: empty
      }
    }
    mandelbrot.Write();
  }
}

void WriteOtherFields()
{
  TRandom3 random(16);  // an own generator keeps all other example data unchanged
  {  // monthly atmospheric CO2 since 1960: a growing trend with a seasonal cycle (maximum in May)
    std::ofstream table(kFolder + "co2.csv");
    table << "year,co2,deseasonalized\n";
    for (int year = 1960; year <= 2025; ++year) {
      for (int month = 1; month <= 12; ++month) {
        const double t = year - 1960 + (month - 0.5) / 12.;
        const double trend = 316. + 0.8 * t + 0.0125 * t * t + random.Gaus(0., 0.15);
        const double co2 = trend + 3. * std::sin(2. * TMath::Pi() * (month - 2.) / 12.) + random.Gaus(0., 0.3);
        table << year + (month - 0.5) / 12. << "," << co2 << "," << trend << "\n";
      }
    }
  }
  {  // a star catalogue: main sequence, red giants with their clump and white dwarfs, as colour index B-V and luminosity
    std::ofstream table(kFolder + "stars.csv");
    table << "bv,logL\n";
    for (int i = 0; i < 15000; ++i) {
      const double kind = random.Uniform();
      double bv{}, logL{};
      if (kind < 0.80) {  // main sequence: more cool than hot stars
        bv = -0.25 + 2.05 * std::pow(random.Uniform(), 0.6);
        logL = -3.1 * (bv - 0.65) + random.Gaus(0., 0.25);
      } else if (kind < 0.97) {  // red giant branch, and the red clump at B-V ~ 1, log L ~ 1.7
        const bool clump = random.Uniform() < 0.4;
        bv = clump ? random.Gaus(1.0, 0.05) : random.Uniform(0.85, 1.7);
        logL = clump ? random.Gaus(1.7, 0.08) : 0.6 + 2.2 * (bv - 0.85) + random.Gaus(0., 0.15);
      } else {  // white dwarfs: hot but faint
        bv = random.Uniform(-0.25, 0.6);
        logL = -2.6 - 1.5 * bv + random.Gaus(0., 0.2);
      }
      table << bv << "," << logL << "\n";
    }
  }
  {  // spike times of a neuron in 40 trials: 8 Hz spontaneous rate, a burst of 60 Hz after the stimulus at 0 ms that decays
    std::ofstream table(kFolder + "spikes.csv");
    table << "trial,time\n";
    auto rate = [](double t) { return 8. + ((t > 30.) ? 70. * std::exp(-(t - 30.) / 120.) : 0.); };  // Hz, t in ms
    for (int trial = 1; trial <= 40; ++trial) {
      for (double t = -500.; t < 1000.;) {  // Poisson process by thinning: candidates at the maximum rate
        t += random.Exp(1000. / 78.);
        if (t < 1000. && random.Uniform() < rate(t) / 78.) table << trial << "," << t << "\n";
      }
    }
  }
  TRandom3 more(30);  // the tables below have their own generator: the ones above stay unchanged
  // global mean surface temperature since 1880 relative to 1951-1980 (an interpolated trend with year-to-year noise that
  // carries over, as from El Nino), with its 11-year running mean (narrower at the ends); and by latitude since 1950, warming
  // fastest in the Arctic
  auto trend = [](double year) {
    const std::vector<std::pair<double, double>> points = {{1880., -0.2}, {1910., -0.38}, {1944., 0.05}, {1976., -0.05}, {2000., 0.42}, {2025., 1.25}};
    for (size_t i = 1; i < points.size(); ++i) {
      if (year <= points[i].first) {
        const double t = (year - points[i - 1].first) / (points[i].first - points[i - 1].first);
        return points[i - 1].second + (0.5 - 0.5 * std::cos(TMath::Pi() * t)) * (points[i].second - points[i - 1].second);
      }
    }
    return points.back().second;
  };
  {
    std::vector<double> anomaly;
    double carried = 0.;
    for (int year = 1880; year <= 2025; ++year) {
      carried = 0.5 * carried + more.Gaus(0., 0.09);
      anomaly.push_back(trend(year) + carried);
    }
    std::ofstream table(kFolder + "temperature.csv");
    table << "year,anomaly,smoothed\n";
    for (size_t i = 0; i < anomaly.size(); ++i) {
      const size_t half = std::min({size_t{5}, i, anomaly.size() - 1 - i});
      double sum = 0.;
      for (size_t k = i - half; k <= i + half; ++k) sum += anomaly[k];
      table << 1880 + i << "," << anomaly[i] << "," << sum / (2 * half + 1) << "\n";
    }
  }
  {
    std::ofstream table(kFolder + "warming.csv");
    table << "year,latitude,anomaly\n";
    for (int year = 1950; year <= 2025; ++year) {
      for (double latitude = -87.5; latitude < 90.; latitude += 5.) {
        const double amplification = 0.75 + 2.4 * std::pow(std::max(0., latitude) / 90., 3.) + 0.4 * (latitude < -65.);
        const double noise = 0.1 + 0.35 * std::pow(std::fabs(latitude) / 90., 4.);
        table << year << "," << latitude << "," << amplification * (trend(year) - trend(1965.)) + more.Gaus(0., noise) << "\n";
      }
    }
  }
  {  // an action potential train of the Hodgkin-Huxley model (squid giant axon, 6.3 degrees C) during a current step of 10 uA/cm^2
    // from 10 to 70 ms: membrane voltage in mV, integrated with small Euler steps and written every 0.05 ms
    std::ofstream table(kFolder + "membrane.csv");
    table << "time,voltage,current\n";
    auto rates = [](double v) {  // alpha and beta of m, h, n in 1/ms, v in mV
      const double u = v + 65.;
      return std::array<double, 6>{0.1 * (25. - u) / (std::exp((25. - u) / 10.) - 1.), 4. * std::exp(-u / 18.), 0.07 * std::exp(-u / 20.),
                                   1. / (std::exp((30. - u) / 10.) + 1.), 0.01 * (10. - u) / (std::exp((10. - u) / 10.) - 1.), 0.125 * std::exp(-u / 80.)};
    };
    double v = -65., m = 0.053, h = 0.596, n = 0.318;
    constexpr double kDt = 0.001;  // ms
    for (int step = 0; step <= 100000; ++step) {
      const double t = step * kDt, current = (t >= 10. && t < 70.) ? 10. : 0.;
      if (step % 50 == 0) table << t << "," << v << "," << current << "\n";
      const auto [am, bm, ah, bh, an, bn] = rates(v);
      const double ionic = 120. * m * m * m * h * (v - 50.) + 36. * n * n * n * n * (v + 77.) + 0.3 * (v + 54.387);
      v += kDt * (current - ionic);  // membrane capacitance 1 uF/cm^2
      m += kDt * (am * (1. - m) - bm * m);
      h += kDt * (ah * (1. - h) - bh * h);
      n += kDt * (an * (1. - n) - bn * n);
    }
  }
  {  // orientation tuning of a neuron in the primary visual cortex: spikes counted in 20 presentations of a grating per orientation;
    // a von Mises function of twice the angle (orientations repeat after 180 degrees), preferred orientation 60 degrees
    std::ofstream table(kFolder + "tuning.csv");
    table << "orientation,rate,rate_err\n";
    for (double orientation = 0.; orientation < 180.; orientation += 11.25) {
      const double rate = 2. + 38. * std::exp(2.5 * (std::cos(2. * (orientation - 60.) * TMath::DegToRad()) - 1.));  // spikes/s
      constexpr int kTrials = 20;
      constexpr double kWindow = 0.5;  // s
      const double counts = more.Poisson(rate * kTrials * kWindow);
      table << orientation << "," << counts / (kTrials * kWindow) << "," << std::sqrt(counts) / (kTrials * kWindow) << "\n";
    }
  }
}

// --------------------------------------------------------------------------------------------------
// astronomy.root, trigger.root, timeline.root
// --------------------------------------------------------------------------------------------------

// a spiral galaxy's rotation curve with the contributions of its mass components, and the angular power spectrum of the
// cosmic microwave background
void WriteAstronomy()
{
  TFile file((kFolder + "astronomy.root").data(), "RECREATE");
  TRandom3 random(29);
  file.mkdir("rotation")->cd();
  {  // circular velocity v^2 = sum of the components: a Hernquist bulge, an exponential disk (Freeman), a pseudo-isothermal dark
    // halo; without the halo the curve would fall beyond the disk, the measured one stays flat
    auto bulge = [](double r) { return std::sqrt(4.3e-6 * 1.5e10 * r) / (r + 0.6); };  // G in kpc (km/s)^2 / M_sun, M = 1.5e10 M_sun
    auto disk = [](double r) {
      constexpr double kScale = 3.;  // kpc
      const double y = r / (2. * kScale);
      return 150. / 0.44 * y * std::sqrt(std::max(0., TMath::BesselI0(y) * TMath::BesselK0(y) - TMath::BesselI1(y) * TMath::BesselK1(y)));  // 150 km/s at most
    };
    auto halo = [](double r) { return 175. * std::sqrt(1. - 6. / r * std::atan(r / 6.)); };  // v_inf = 175 km/s, core 6 kpc
    auto total = [&](double r) { return std::sqrt(std::pow(bulge(r), 2.) + std::pow(disk(r), 2.) + std::pow(halo(r), 2.)); };
    for (const auto& [name, component] : std::vector<std::pair<const char*, std::function<double(double)>>>{{"bulge", bulge}, {"disk", disk}, {"halo", halo}, {"total", total}}) {
      TGraph graph;
      for (int i = 1; i <= 300; ++i) graph.AddPoint(0.1 * i, component(0.1 * i));
      graph.Write(name);
    }
    TGraphErrors measured;
    for (double r = 1.; r <= 29.; r += 1.25) {
      const double error = 2.5 + 0.12 * r;  // km/s, growing with the faint outer gas
      measured.AddPointError(r, total(r) + random.Gaus(0., error), 0., error);
    }
    measured.Write("measured");
  }
  file.mkdir("cmb")->cd();
  {  // D_l = l (l + 1) C_l / 2 pi of the temperature anisotropies: the Sachs-Wolfe plateau, the acoustic peaks and the damping tail;
    // the model is a spline through the peaks and troughs, the measurement scatters around it with cosmic variance and noise
    const std::vector<std::pair<double, double>> anchors = {
      {2., 1000.}, {10., 900.}, {30., 1050.}, {60., 1500.}, {100., 2550.}, {150., 4300.}, {190., 5450.}, {220., 5750.}, {250., 5400.},
      {300., 4000.}, {350., 2550.}, {415., 1800.}, {470., 2150.}, {540., 2600.}, {610., 2250.}, {680., 1900.}, {750., 2300.},
      {815., 2500.}, {900., 1900.}, {1000., 1150.}, {1070., 1200.}, {1130., 1300.}, {1200., 1050.}, {1270., 800.}, {1350., 780.},
      {1420., 830.}, {1500., 700.}, {1580., 520.}, {1650., 500.}, {1730., 480.}, {1850., 350.}, {2000., 250.}, {2200., 170.}, {2500., 100.}};
    std::vector<double> l, d;
    for (const auto& [ell, value] : anchors) {
      l.push_back(std::log(ell));
      d.push_back(std::log(value));
    }
    TSpline3 spline("spline", l.data(), d.data(), l.size());
    auto model = [&spline](double ell) { return std::exp(spline.Eval(std::log(ell))); };
    TGraph theory;
    for (int ell = 2; ell <= 2500; ell += (ell < 100) ? 1 : 5) theory.AddPoint(ell, model(ell));
    theory.Write("model");
    TGraphErrors measured;  // bins of 4 multipoles up to 29, of 30 above, 60% of the sky
    for (int low = 2; low < 2500; low += (low < 30) ? 4 : 30) {
      const int width = (low < 30) ? 4 : 30;
      const double ell = low + 0.5 * (width - 1);
      const double noise = 30. * std::pow(ell / 1000., 2.) * std::exp(std::pow(ell / 1800., 2.));
      const double error = std::sqrt(2. / ((2. * ell + 1.) * width * 0.6)) * (model(ell) + noise);
      measured.AddPointError(ell, model(ell) + random.Gaus(0., error), 0.5 * width, error);
    }
    measured.Write("measured");
  }
}

// the gamma-ray sky above 1 GeV in galactic coordinates (longitude l, latitude b in degrees, cells of 2 degrees): the diffuse
// emission of cosmic rays hitting the interstellar gas (a thin disk, brightest towards the centre), the isotropic extragalactic
// background, the two Fermi bubbles above and below the centre, pulsars along the plane and blazars all over the sky
void WriteGammaRaySky()
{
  TFile file((kFolder + "astronomy.root").data(), "UPDATE");
  TRandom3 random(34);
  file.mkdir("sky")->cd();
  TH2D sky("gammaRays", ";galactic longitude #it{l} (deg);galactic latitude #it{b} (deg);photons per cell", 180, -180., 180., 90, -90., 90.);
  auto intensity = [](double l, double b) {  // photons per square degree of exposure
    const double disk = 60. * std::exp(-std::fabs(b) / 3.5) * (0.25 + std::exp(-std::fabs(l) / 35.));
    const double lobe = std::pow(l / 20., 2.) + std::pow((std::fabs(b) - 27.) / 24., 2.);  // two lobes of 40 x 50 degrees
    const double bubbles = 1.2 / (1. + std::exp((lobe - 1.) / 0.08));  // with a soft edge
    return disk + bubbles + 1.;
  };
  for (int i = 1; i <= sky.GetNbinsX(); ++i) {
    for (int j = 1; j <= sky.GetNbinsY(); ++j) {
      const double l = sky.GetXaxis()->GetBinCenter(i), b = sky.GetYaxis()->GetBinCenter(j);
      const double area = 4. * std::cos(b * TMath::DegToRad());  // square degrees of the cell
      sky.SetBinContent(i, j, random.Poisson(area * intensity(l, b)));
    }
  }
  for (int source = 0; source < 70; ++source) {
    const bool pulsar = source < 30;
    const double l = pulsar ? random.Gaus(0., 60.) : random.Uniform(-180., 180.);
    const double b = pulsar ? random.Gaus(0., 1.5) : TMath::RadToDeg() * std::asin(random.Uniform(-1., 1.));
    const int photons = random.Poisson(150. * std::pow(random.Uniform(0.02, 1.), -1.4));  // many faint, few bright sources
    for (int k = 0; k < photons; ++k) sky.Fill(TVector2::Phi_mpi_pi((l + random.Gaus(0., 1.)) * TMath::DegToRad()) * TMath::RadToDeg(), b + random.Gaus(0., 1.));
  }
  sky.Write();
}

// the surface warming of 2015-2024 against 1951-1980 on cells of 2 degrees, on the land of ROOT's earth.dat (one point per cell of
// 1 degree with land; the fraction of land of each cell from its four points): land warms faster than the ocean, the Arctic three
// to four times the global mean, the Southern Ocean little, and south of Greenland the North Atlantic even cooled (the warming hole)
void WriteClimate()
{
  TFile file((kFolder + "climate.root").data(), "RECREATE");
  TRandom3 random(35);
  TH2D landFraction("landFraction", "", 180, -180., 180., 90, -90., 90.);
  // conda-forge ships the tutorials apart (root-tutorials), in the folder root-config names, not in the one ROOT itself names
  std::string earth = std::string(gROOT->GetTutorialDir()) + "/visualisation/graphics/earth.dat";
  if (gSystem->AccessPathName(earth.data())) {
    const TString tutorials = gSystem->GetFromPipe(TROOT::GetBinDir() + "/root-config --tutdir 2>/dev/null");
    if (!tutorials.IsNull()) earth = std::string(tutorials.Data()) + "/visualisation/graphics/earth.dat";
  }
  std::ifstream in(earth);
  if (!in) Error("WriteClimate", "%s (from the tutorials of ROOT) not found: the warming map has no continents, the lightning map is empty", earth.data());
  double lon{}, lat{};
  while (in >> lon >> lat) landFraction.Fill(lon - 0.5, lat + 0.5, 0.25);
  TH2D warming("warmingMap", ";longitude (deg);latitude (deg);anomaly to 1951-1980 (K)", 180, -180., 180., 90, -90., 90.);
  for (int i = 1; i <= warming.GetNbinsX(); ++i) {
    for (int j = 1; j <= warming.GetNbinsY(); ++j) {
      const double x = warming.GetXaxis()->GetBinCenter(i), y = warming.GetYaxis()->GetBinCenter(j);
      const double arctic = 1. + 2.1 * std::pow(std::max(0., (y - 45.) / 45.), 1.5);
      const double southernOcean = 1. - 0.75 * std::exp(-std::pow((y + 57.) / 11., 2.));
      const double hole = 1.3 * std::exp(-std::pow((x + 38.) / 13., 2.) - std::pow((y - 55.) / 6., 2.));
      const double ocean = 0.75 * arctic * southernOcean - hole, land = 1.35 * arctic;
      const double fraction = std::min(1., landFraction.GetBinContent(i, j));
      warming.SetBinContent(i, j, ocean + fraction * (land - ocean) + random.Gaus(0., 0.04));
    }
  }
  warming.Write();

  // a TH2Poly map with own polygons: lightning flashes per km^2 and year over Europe on hexagonal cells, one where at least two of
  // the four cells of earth.dat around its centre are land. The hexagons are regular on a map whose degree of longitude is
  // cos(52 deg) of a degree of latitude (an equirectangular map true at 52 deg, as the example draws it). The flash density falls
  // from the Mediterranean to the north, with the maximum south of the Alps and more over the Balkans and the Pyrenees, little
  // over the desert
  std::set<std::pair<int, int>> landCells;  // the cells of 1 degree with land, by the lower left corner
  in.clear();
  in.seekg(0);
  while (in >> lon >> lat) landCells.insert({static_cast<int>(std::lround(lon)) - 1, static_cast<int>(std::lround(lat))});
  const double stretch = std::cos(52. * TMath::DegToRad()), radius = 0.6;  // radius of a hexagon in degrees of latitude
  const double lonMin = -12., lonMax = 33., latMin = 34., latMax = 72.;
  TH2Poly lightning("lightningEurope", ";longitude (deg);latitude (deg);lightning flashes per km^{2} and year", lonMin, lonMax, latMin, latMax);
  const double width = std::sqrt(3.) * radius;  // between neighbouring centres of a row, in stretched degrees of longitude
  const double cellArea = 1.5 * std::sqrt(3.) * radius * radius / stretch;  // in square degrees of longitude and latitude
  for (int row = 0; latMin + radius * (1. + 1.5 * row) <= latMax; ++row) {
    const double y = latMin + radius * (1. + 1.5 * row);
    for (int column = 0; lonMin + (width * (1. + column + 0.5 * (row % 2))) / stretch <= lonMax; ++column) {
      const double x = lonMin + (width * (0.5 + column + 0.5 * (row % 2))) / stretch;
      int land{};  // of the four cells of 1 degree around the centre (a single cell would leave holes where earth.dat has gaps)
      for (double dx : {-0.5, 0.5}) {
        for (double dy : {-0.5, 0.5}) land += landCells.count({static_cast<int>(std::floor(x + dx)), static_cast<int>(std::floor(y + dy))});
      }
      if (land < 2) continue;
      std::array<double, 6> lons{}, lats{};
      for (int k = 0; k < 6; ++k) {
        const double angle = (30. + 60. * k) * TMath::DegToRad();
        lons[k] = x + radius * std::cos(angle) / stretch;
        lats[k] = y + radius * std::sin(angle);
      }
      const int bin = lightning.AddBin(6, lons.data(), lats.data());
      const double hotspots = 4. * std::exp(-0.5 * (std::pow((x - 10.) / 2.5, 2.) + std::pow((y - 45.5) / 1.5, 2.)))  // south of the Alps
                              + 2. * std::exp(-0.5 * (std::pow((x - 18.) / 3., 2.) + std::pow((y - 43.) / 2., 2.)))    // Balkans, Adriatic
                              + 1.5 * std::exp(-0.5 * (std::pow(x / 2., 2.) + std::pow((y - 42.5) / 1., 2.)));        // Pyrenees
      const double desert = (y < 37. && x < 12.) ? 0.3 : 1.;
      const double density = desert * 2.5 * std::exp(-(y - 36.) / 7.) + hotspots;
      const double km2 = cellArea * 111.2 * 111.2 * std::cos(y * TMath::DegToRad());
      lightning.SetBinContent(bin, random.Poisson(density * km2) / km2);
    }
  }
  lightning.Write();
}

// muon trigger efficiencies as TEfficiency objects: passing and total counts kept together, the errors from binomial intervals
void WriteTriggerEfficiency()
{
  TFile file((kFolder + "trigger.root").data(), "RECREATE");
  TRandom3 random(27);
  // efficiency of a muon trigger with a gap of the chambers at eta = 0, the transition from barrel to end caps at |eta| = 1.05,
  // and support structures (the feet of the detector) at two phi in the barrel; the second year has repaired chambers
  auto efficiency = [](double eta, double phi, bool repaired) {
    double eff = (std::fabs(eta) < 1.05) ? 0.80 : 0.90;
    if (std::fabs(eta) < 0.1) eff *= 0.35;
    if (std::fabs(std::fabs(eta) - 1.05) < 0.08) eff *= 0.7;
    if (std::fabs(eta) < 1.05 && (std::fabs(phi + 1.2) < 0.15 || std::fabs(phi + 1.95) < 0.15)) eff *= 0.4;
    if (!repaired && eta > 0.4 && eta < 0.7 && phi > 0.5 && phi < 1.2) eff *= 0.6;
    return eff;
  };
  for (const auto& [name, repaired, muons] : {std::tuple<const char*, bool, int>{"eta_2023", false, 60000}, std::tuple<const char*, bool, int>{"eta_2024", true, 200000}}) {
    TEfficiency eff(name, ";#eta;trigger efficiency", 50, -2.5, 2.5);
    for (int i = 0; i < muons; ++i) {
      const double eta = random.Uniform(-2.5, 2.5), phi = random.Uniform(-TMath::Pi(), TMath::Pi());
      eff.Fill(random.Uniform() < efficiency(eta, phi, repaired), eta);
    }
    eff.Write();
  }
  TEfficiency map("etaPhi_2023", ";#eta;#varphi (rad);trigger efficiency", 50, -2.5, 2.5, 64, -TMath::Pi(), TMath::Pi());
  for (int i = 0; i < 2000000; ++i) {
    const double eta = random.Uniform(-2.5, 2.5), phi = random.Uniform(-TMath::Pi(), TMath::Pi());
    map.Fill(random.Uniform() < efficiency(eta, phi, false), eta, phi);
  }
  map.Write();
}

// diphoton candidates with the integrated luminosity at which each was recorded: the Higgs peak grows out of the background
void WriteTimeline()
{
  TFile file((kFolder + "timeline.root").data(), "RECREATE");
  TRandom3 random(28);
  TTree tree("diphoton", "diphoton candidates");
  float mass{}, lumi{};
  tree.Branch("mass", &mass);
  tree.Branch("lumi", &lumi);
  constexpr double kSlope = 22.;  // GeV
  constexpr int kBackground = 110000, kSignal = 1400;  // in 140 fb^-1 between 100 and 160 GeV
  for (int i = 0; i < kBackground + kSignal; ++i) {
    if (i < kBackground) {
      do {
        mass = static_cast<float>(100. + random.Exp(kSlope));
      } while (mass >= 160.f);
    } else {
      mass = static_cast<float>(random.Gaus(125., 1.7));
    }
    lumi = static_cast<float>(random.Uniform(140.));
    tree.Fill();
  }
  tree.Write();
}

// the clusters of a TPC read out continuously, with GEM readout chambers: collisions at random times
// (50 kHz), each with its charged tracks (helices in a solenoid field of 0.5 T) through the drift volume (|z| < 250 cm); each end
// plate has 18 sectors of 20 deg, each with an inner chamber (63 pad rows of 7.5 mm from 84.85 cm) and an outer one of three
// stacks (34 rows of 10 mm from 134.7 cm, 30 of 12 mm from 170.8 cm, 25 of 15 mm from 208.9 cm), the pad rows straight lines across
// the sector at these distances from the beam; a track leaves a cluster where it crosses the centre of a pad row (looping tracks
// twice). The ionisation electrons drift to the end plate of their half (2.58 cm/us, 97 us over the full length), so that a track
// shows up with its collision and disappears piece by piece, the part nearest to the end plate first
void WriteTPC()
{
  TFile file((kFolder + "tpc.root").data(), "RECREATE");
  TRandom3 random(34);  // an own generator keeps all other example data unchanged
  TTree tree("clusters", "TPC clusters");
  float x{}, y{}, z{}, t0{};
  tree.Branch("x", &x);
  tree.Branch("y", &y);
  tree.Branch("z", &z);
  tree.Branch("t0", &t0);
  std::vector<double> rows;  // distances of the pad row centres from the beam, cm
  for (const auto& [start, nRows, length] : std::vector<std::tuple<double, int, double>>{{84.85, 63, 0.75}, {134.7, 34, 1.}, {170.8, 30, 1.2}, {208.9, 25, 1.5}}) {
    for (int row = 0; row < nRows; ++row) rows.push_back(start + (row + 0.5) * length);
  }
  constexpr double kOuter = 246.4, kLength = 250., kStep = 0.2;  // cm; kStep: along the track
  for (double time = -110. + random.Exp(20.); time < 200.; time += random.Exp(20.)) {  // collision times in us, 50 kHz (the frames end at 190 us)
    t0 = static_cast<float>(time);
    const double vertexZ = random.Gaus(0., 6.);
    for (int track = random.Poisson(40.); track > 0; --track) {
      const double pt = 0.15 + random.Exp(0.45), eta = random.Uniform(-0.9, 0.9), phi0 = random.Uniform(0., TMath::TwoPi());
      const double charge = random.Uniform() < 0.5 ? -1. : 1.;
      const double radius = pt / (0.3 * 0.5) * 100.;  // of the helix in cm: pT / (0.3 B), B in T, pT in GeV
      double lastX = 0., lastY = 0., lastRow = 0.;
      for (double s = kStep; s < TMath::Pi() * radius; s += kStep) {  // path length in the transverse plane, up to half a turn
        const double phi = phi0 - charge * s / radius;
        const double px = radius / charge * (std::sin(phi0) - std::sin(phi)), py = radius / charge * (std::cos(phi) - std::cos(phi0));
        const double pz = vertexZ + s * std::sinh(eta);
        // the distance from the beam along the middle of the sector the track is in
        const double middle = (std::floor(std::atan2(py, px) / TMath::DegToRad() / 20.) + 0.5) * 20. * TMath::DegToRad();
        const double toRow = px * std::cos(middle) + py * std::sin(middle);
        if (toRow > kOuter || std::abs(pz) > kLength) break;  // the track leaves the drift volume
        for (const double row : rows) {  // a pad row crossed in this step, outwards or (looping) inwards
          if ((lastRow < row) == (toRow < row) || random.Uniform() > 0.95) continue;  // not crossed, or no cluster found
          const double f = (row - lastRow) / (toRow - lastRow);
          x = static_cast<float>(lastX + f * (px - lastX) + random.Gaus(0., 0.08));
          y = static_cast<float>(lastY + f * (py - lastY) + random.Gaus(0., 0.08));
          z = static_cast<float>(pz - (1. - f) * kStep * std::sinh(eta));
          tree.Fill();
        }
        lastX = px;
        lastY = py;
        lastRow = toRow;
      }
    }
  }
  tree.Write();
}

// unsupervised learning: three groups of points in two features, separated by a Gaussian mixture fitted with the EM algorithm
// (the generator does the fit, as an analysis would): the points with the cluster each was assigned to, the cluster map
// over the plane (its contours are the learned borders) and the 2 sigma ellipses of the fitted components
void WriteClustering()
{
  TFile file((kFolder + "clustering.root").data(), "RECREATE");
  TRandom3 random(31);
  struct Component {
    double weight, mx, my, sx, sy, rho;
  };
  const std::array<Component, 3> truth = {Component{0.4, -1.5, 0.5, 0.8, 0.5, 0.5}, Component{0.35, 1.6, 1.4, 0.6, 0.9, -0.3}, Component{0.25, 0.6, -1.6, 0.9, 0.45, 0.2}};
  std::vector<std::array<double, 2>> points;
  for (int i = 0; i < 1500; ++i) {
    const double u = random.Uniform();
    const auto& c = (u < truth[0].weight) ? truth[0] : (u < truth[0].weight + truth[1].weight) ? truth[1] : truth[2];
    const double a = random.Gaus(), b = random.Gaus();
    points.push_back({c.mx + c.sx * a, c.my + c.sy * (c.rho * a + std::sqrt(1. - c.rho * c.rho) * b)});
  }
  // EM for a mixture of three 2D Gaussians, started from three of the points
  std::array<Component, 3> fit = {Component{1. / 3, points[0][0], points[0][1], 1., 1., 0.}, Component{1. / 3, points[1][0], points[1][1], 1., 1., 0.},
                                  Component{1. / 3, points[2][0], points[2][1], 1., 1., 0.}};
  auto density = [](const Component& c, double x, double y) {
    const double u = (x - c.mx) / c.sx, v = (y - c.my) / c.sy, q = (u * u - 2. * c.rho * u * v + v * v) / (1. - c.rho * c.rho);
    return c.weight * std::exp(-0.5 * q) / (2. * TMath::Pi() * c.sx * c.sy * std::sqrt(1. - c.rho * c.rho));
  };
  std::vector<std::array<double, 3>> resp(points.size());
  for (int iteration = 0; iteration < 200; ++iteration) {
    for (size_t i = 0; i < points.size(); ++i) {
      double sum = 0.;
      for (int k = 0; k < 3; ++k) sum += (resp[i][k] = density(fit[k], points[i][0], points[i][1]));
      for (int k = 0; k < 3; ++k) resp[i][k] /= sum;
    }
    for (int k = 0; k < 3; ++k) {
      double n = 0., mx = 0., my = 0.;
      for (size_t i = 0; i < points.size(); ++i) {
        n += resp[i][k];
        mx += resp[i][k] * points[i][0];
        my += resp[i][k] * points[i][1];
      }
      mx /= n;
      my /= n;
      double sxx = 0., syy = 0., sxy = 0.;
      for (size_t i = 0; i < points.size(); ++i) {
        sxx += resp[i][k] * std::pow(points[i][0] - mx, 2.);
        syy += resp[i][k] * std::pow(points[i][1] - my, 2.);
        sxy += resp[i][k] * (points[i][0] - mx) * (points[i][1] - my);
      }
      fit[k] = {n / points.size(), mx, my, std::sqrt(sxx / n), std::sqrt(syy / n), sxy / std::sqrt(sxx * syy)};
    }
  }
  // the components ordered from left to right, so that the cluster numbers do not depend on the start
  std::array<int, 3> order = {0, 1, 2};
  std::sort(order.begin(), order.end(), [&fit](int a, int b) { return fit[a].mx < fit[b].mx; });
  auto assign = [&](double x, double y) {
    int best = 0;
    for (int k = 1; k < 3; ++k) {
      if (density(fit[order[k]], x, y) > density(fit[order[best]], x, y)) best = k;
    }
    return best + 1;
  };
  TTree tree("points", "points with the cluster found for them");
  double x{}, y{};
  int cluster{};
  tree.Branch("x", &x);
  tree.Branch("y", &y);
  tree.Branch("cluster", &cluster);
  for (const auto& point : points) {
    x = point[0];
    y = point[1];
    cluster = assign(x, y);
    tree.Fill();
  }
  tree.Write();
  TH2D map("clusterMap", ";feature 1;feature 2;cluster", 300, -4., 4., 375, -4., 6.);
  for (int ix = 1; ix <= map.GetNbinsX(); ++ix) {
    for (int iy = 1; iy <= map.GetNbinsY(); ++iy) map.SetBinContent(ix, iy, assign(map.GetXaxis()->GetBinCenter(ix), map.GetYaxis()->GetBinCenter(iy)));
  }
  map.Write();
  for (int k = 0; k < 3; ++k) {  // the 2 sigma ellipse of each component, from the eigenvectors of its covariance
    const auto& c = fit[order[k]];
    const double cxx = c.sx * c.sx, cyy = c.sy * c.sy, cxy = c.rho * c.sx * c.sy;
    const double mean = 0.5 * (cxx + cyy), diff = std::sqrt(0.25 * std::pow(cxx - cyy, 2.) + cxy * cxy);
    const double angle = 0.5 * std::atan2(2. * cxy, cxx - cyy), a = 2. * std::sqrt(mean + diff), b = 2. * std::sqrt(mean - diff);
    TGraph ellipse;
    for (int i = 0; i <= 100; ++i) {
      const double t = 2. * TMath::Pi() * i / 100.;
      ellipse.AddPoint(c.mx + a * std::cos(t) * std::cos(angle) - b * std::sin(t) * std::sin(angle), c.my + a * std::cos(t) * std::sin(angle) + b * std::sin(t) * std::cos(angle));
    }
    ellipse.Write(Form("ellipse_%d", k + 1));
  }
  TGraph centres;
  for (int k = 0; k < 3; ++k) centres.AddPoint(fit[order[k]].mx, fit[order[k]].my);
  centres.Write("centres");
}

// a mixture density network for the electron momentum resolution: electrons lose energy by bremsstrahlung in the material in front
// of the tracker, so the resolution p((pT_rec - pT_gen) / pT_gen | pT_gen) has a Gaussian core and a long tail to negative values.
// The fraction of the energy radiated does not depend on the energy (Bethe-Heitler), so the tail is the same at all pT; the core
// widens at high pT, where the curvature of the straighter tracks is measured less precisely, and swallows the start of the tail.
// A strongly radiating electron is often not reconstructed (its kinked track fails the fit), so the tail dies out towards -1.
// The network describes the resolution as four Gaussians whose weights, means and widths depend on pT_gen; the components here are
// what such a network converges to, obtained with an EM fit of four Gaussians in narrow pT_gen bins (up to the slice shown).
// Versus |eta| the tail changes: the material crossed grows as cosh(eta) and peaks where the services of the barrel leave the
// detector, so the weights move from the core to the tail
void WriteMixtureDensity()
{
  TFile file((kFolder + "mdn.root").data(), "RECREATE");
  TRandom3 random(32);
  constexpr double kMaterial = 0.1;  // effective radiation lengths for the momentum measurement (central barrel)
  auto gamma = [](TRandom3& rng, double shape) {  // Gamma(shape, 1) for shape < 1: Marsaglia-Tsang for shape + 1, times U^(1 / shape)
    const double d = shape + 1. - 1. / 3., c = 1. / std::sqrt(9. * d);
    double v = 0.;
    while (true) {
      const double n = rng.Gaus();
      v = std::pow(1. + c * n, 3.);
      if (v > 0. && std::log(rng.Uniform()) < 0.5 * n * n + d - d * v + d * std::log(v)) break;
    }
    return d * v * std::pow(rng.Uniform(), 1. / shape);
  };
  // the relative pT deviation of one electron after the given material, or false if it is lost in the reconstruction
  auto electron = [&gamma](TRandom3& rng, double ptGen, double material, double& deltaPt) {
    // Bethe-Heitler: the fraction z of the energy kept after t radiation lengths has -ln z distributed as Gamma(t / ln 2, 1)
    const double lnKept = gamma(rng, material / std::log(2.));
    if (rng.Uniform() > std::exp(-lnKept / 0.3)) return false;  // a kinked track fails the fit
    // multiple scattering (growing with the material) and the curvature measurement (proportional to pT)
    const double resolution = std::sqrt(std::pow(0.01, 2.) * (material / kMaterial) + std::pow(0.0015 * ptGen, 2.));
    deltaPt = std::exp(-lnKept) * (1. + rng.Gaus(0., resolution)) - 1.;
    return true;
  };
  struct Gauss {
    double weight, mean, sigma;
  };
  // EM fit of four Gaussians (the core and three for the tail) in bins of the first value of the sample; each bin starts from the
  // result of the previous one, so that the components change smoothly, as a network's do
  auto fitBins = [](const std::vector<std::pair<double, double>>& sample, const std::vector<double>& edges) {
    std::vector<std::array<Gauss, 4>> fits;
    std::array<Gauss, 4> fit = {Gauss{0.5, 0., 0.01}, Gauss{0.2, -0.05, 0.04}, Gauss{0.15, -0.15, 0.08}, Gauss{0.15, -0.4, 0.2}};
    for (size_t bin = 0; bin + 1 < edges.size(); ++bin) {
      std::vector<double> values;
      for (const auto& [x, delta] : sample) {
        if (x >= edges[bin] && x < edges[bin + 1]) values.push_back(delta);
      }
      std::vector<std::array<double, 4>> resp(values.size());
      for (int iteration = 0; iteration < 150; ++iteration) {
        for (size_t i = 0; i < values.size(); ++i) {
          double sum = 0.;
          for (int k = 0; k < 4; ++k) sum += (resp[i][k] = fit[k].weight * TMath::Gaus(values[i], fit[k].mean, fit[k].sigma, true));
          for (int k = 0; k < 4; ++k) resp[i][k] /= std::max(sum, 1e-300);
        }
        for (int k = 0; k < 4; ++k) {
          double n = 0., mean = 0., var = 0.;
          for (size_t i = 0; i < values.size(); ++i) {
            n += resp[i][k];
            mean += resp[i][k] * values[i];
          }
          mean /= n;
          for (size_t i = 0; i < values.size(); ++i) var += resp[i][k] * std::pow(values[i] - mean, 2.);
          fit[k] = {n / values.size(), mean, std::max(std::sqrt(var / n), 0.003)};
        }
      }
      std::sort(fit.begin(), fit.end(), [](const Gauss& a, const Gauss& b) { return a.mean > b.mean; });  // the core first
      fits.push_back(fit);
    }
    return fits;
  };
  TTree tree("electrons", "electrons: pT_gen and the relative pT deviation");  // every second electron of the fit, as floats
  float ptGenStored{}, deltaPtStored{};
  tree.Branch("ptGen", &ptGenStored);
  tree.Branch("deltaPt", &deltaPtStored);
  double ptGen{}, deltaPt{};
  constexpr size_t kElectrons = 600000;
  std::vector<std::pair<double, double>> sample;
  while (sample.size() < kElectrons) {
    ptGen = 0.5 * std::pow(100., random.Uniform());  // log-uniform from 0.5 to 50 GeV/c
    if (!electron(random, ptGen, kMaterial, deltaPt)) continue;
    if (sample.size() % 2 == 0) {
      ptGenStored = static_cast<float>(ptGen);
      deltaPtStored = static_cast<float>(deltaPt);
      tree.Fill();
    }
    sample.emplace_back(ptGen, deltaPt);
  }
  tree.Write();
  // the bin 2 < pT_gen < 2.5 GeV/c: the four weighted components and their sum as densities of the deviation
  const auto slice = fitBins(sample, {0.5, 0.6, 0.8, 1., 1.2, 1.5, 2., 2.5}).back();
  TGraph total;
  std::array<TGraph, 4> single;
  for (int i = 0; i <= 600; ++i) {
    const double r = -1. + 1.15 * i / 600.;
    double sum = 0.;
    for (int k = 0; k < 4; ++k) {
      const double value = slice[k].weight * TMath::Gaus(r, slice[k].mean, slice[k].sigma, true);
      single[k].AddPoint(r, value);
      sum += value;
    }
    total.AddPoint(r, sum);
  }
  for (int k = 0; k < 4; ++k) {
    single[k].SetTitle(Form("%.2f", slice[k].weight));  // the mixing weight, for the legend
    single[k].Write(Form("slice_component_%d", k + 1));
  }
  total.Write("slice_total");
  // the components versus |eta| for 1 < pT_gen < 10 GeV/c: the material crossed by a straight track through the barrel layers grows
  // as cosh(eta), plus the services (cables, cooling) that leave the barrel around |eta| = 1.4
  TRandom3 randomEta(36);  // an own generator keeps the electrons above unchanged
  auto material = [](double eta) { return kMaterial * std::cosh(eta) + 0.12 * std::exp(-0.5 * std::pow((eta - 1.4) / 0.25, 2.)); };
  std::vector<std::pair<double, double>> sampleEta;
  while (sampleEta.size() < kElectrons) {
    const double eta = 2.5 * randomEta.Uniform();  // |eta| uniform up to 2.5
    ptGen = std::pow(10., randomEta.Uniform());  // log-uniform from 1 to 10 GeV/c
    if (electron(randomEta, ptGen, material(eta), deltaPt)) sampleEta.emplace_back(eta, deltaPt);
  }
  std::vector<double> edgesEta;
  for (int bin = 0; bin <= 20; ++bin) edgesEta.push_back(0.125 * bin);
  const auto fits = fitBins(sampleEta, edgesEta);
  for (int k = 0; k < 4; ++k) {  // the components as bands (mean +- sigma) and their weights at the centres of the bins
    TGraphAsymmErrors band;
    TGraph weight;
    for (size_t bin = 0; bin < fits.size(); ++bin) {
      const double centre = 0.125 * (bin + 0.5);
      band.AddPointError(centre, fits[bin][k].mean, 0., 0., fits[bin][k].sigma, fits[bin][k].sigma);
      weight.AddPoint(centre, fits[bin][k].weight);
    }
    band.Write(Form("component_%d", k + 1));
    weight.Write(Form("weight_%d", k + 1));
  }
  TGraph materialGraph;
  for (int i = 0; i <= 250; ++i) materialGraph.AddPoint(0.01 * i, material(0.01 * i));
  materialGraph.Write("material");
}

// electronics: the characterisation of a hybrid pixel chip (threshold scans and tuning), the pulse shapes and the frequency response
// of its analogue front end (a charge-sensitive amplifier with a CR-RC^2 shaper), and eye diagrams of its serial data link
void WriteElectronics()
{
  TFile file((kFolder + "electronics.root").data(), "RECREATE");
  TRandom3 random(33);  // an own generator keeps all other example data unchanged
  file.mkdir("pixelChip")->cd();
  {  // threshold scans: 50 charge injections per step into three pixels, the hit efficiency with Clopper-Pearson intervals and an
    // erf fit, whose mean is the threshold and whose width the noise of the pixel (both in the title of the graph, for the legend)
    constexpr int kInjections = 50;
    for (const auto& [name, threshold, noise] : std::vector<std::tuple<const char*, double, double>>{{"A", 880., 60.}, {"B", 1000., 75.}, {"C", 1150., 110.}}) {
      TGraphAsymmErrors scan;
      for (double charge = 0.; charge <= 2000.; charge += 50.) {
        int hits = 0;
        for (int i = 0; i < kInjections; ++i) hits += (charge + random.Gaus(0., noise) > threshold);
        const double efficiency = static_cast<double>(hits) / kInjections;
        const int point = scan.GetN();
        scan.AddPoint(charge, efficiency);
        scan.SetPointError(point, 0., 0., efficiency - TEfficiency::ClopperPearson(kInjections, hits, 0.683, false), TEfficiency::ClopperPearson(kInjections, hits, 0.683, true) - efficiency);
      }
      TF1 fit(Form("fit_%s", name), "0.5*(1+TMath::Erf((x-[0])/(sqrt(2)*[1])))", 0., 2000.);
      fit.SetParameters(1000., 80.);
      scan.Fit(&fit, "Q0N");
      scan.SetTitle(Form("%.0f e^{#minus}, noise %.0f e^{#minus}", fit.GetParameter(0), fit.GetParameter(1)));
      scan.Write(Form("scan_%s", name));
      fit.SetNpx(500);
      fit.Write();
    }
  }
  {  // the thresholds of all 128 x 64 pixels before and after tuning: before, all 4-bit trim DACs are at 7; the threshold varies from pixel
    // to pixel, between the double columns (which share their biasing) and over the rows, as the supply voltage drops with the
    // distance from the periphery at row 0; the trim DAC of each pixel is then set to bring it closest to the target of 1000 e,
    // in steps of about 40 e, and pixels beyond the reach of the DAC stay off the target (the tails); the noisy double
    // column 86-87 and a few single pixels are masked
    TTree tree("pixels", "pixel matrix");
    int col{}, row{}, trim{};
    float thresholdUntuned{}, threshold{}, noise{};
    bool masked{};
    tree.Branch("col", &col);
    tree.Branch("row", &row);
    tree.Branch("thresholdUntuned", &thresholdUntuned);
    tree.Branch("threshold", &threshold);
    tree.Branch("noise", &noise);
    tree.Branch("trim", &trim);
    tree.Branch("masked", &masked);
    TH1D tuned("tuned", "", 140, 400., 1800.);  // the binning of the plot thresholdTuning, so that the fit is per bin
    std::array<double, 64> doubleColumnOffset{};
    for (auto& offset : doubleColumnOffset) offset = random.Gaus(0., 30.);
    for (col = 0; col < 128; ++col) {
      for (row = 0; row < 64; ++row) {
        const double distance = row / 63.;
        thresholdUntuned = static_cast<float>(900. + 250. * distance * (2. - distance) + doubleColumnOffset[col / 2] + random.Gaus(0., 90.));
        const double step = 40. * random.Gaus(1., 0.08);  // the trim steps differ from pixel to pixel
        trim = std::clamp(static_cast<int>(std::lround(7. + (thresholdUntuned - 1000.) / 40.)), 0, 15);
        threshold = static_cast<float>(thresholdUntuned - (trim - 7) * step + random.Gaus(0., 5.));  // and the precision of the scan
        noise = static_cast<float>(std::max(30., random.Gaus(75., 8.)));
        masked = (col / 2 == 43) || random.Uniform() < 0.003;
        if (!masked) tuned.Fill(threshold);
        tree.Fill();
      }
    }
    tree.Write();
    TF1 fit("fitTuned", "gaus", 850., 1150.);
    tuned.Fit(&fit, "Q0NR");
    fit.SetTitle(Form("Gaussian, #sigma = %.0f e^{#minus}", fit.GetParameter(2)));
    fit.SetRange(400., 1800.);
    fit.SetNpx(1000);
    fit.Write();
  }
  file.mkdir("frontEnd")->cd();
  {  // the shaper output on an oscilloscope (0.5 ns samples, 1.5 mV noise) for three injected charges: a CR-RC^2 pulse peaking at
    // 50 ns with 25 mV per 1000 e; a larger pulse crosses a fixed threshold earlier (time walk) and stays above it longer (time over threshold)
    constexpr double kPeaking = 50., kGain = 25.;  // ns, mV per ke
    for (const int charge : {2, 5, 10}) {
      TGraph pulse;
      for (int i = 0; i <= 640; ++i) {
        const double t = -20. + 0.5 * i, x = t / kPeaking;
        pulse.AddPoint(t, (t > 0. ? kGain * charge * x * x * std::exp(2. * (1. - x)) : 0.) + random.Gaus(0., 1.5));
      }
      pulse.Write(Form("pulse_%dke", charge));
    }
  }
  {  // the frequency response of the shaper at two peaking times, measured with a network analyser (frequency in MHz): gain normalised to its maximum,
    // and phase; the ideal CR-RC^2 response H = s tau / (1 + s tau)^3 (tau = peaking time / 2) as model, while the measurement
    // also has the pole of the preamplifier at 300 MHz
    for (const int peaking : {25, 100}) {
      const double tau = 0.5e-9 * peaking;
      auto response = [tau](double frequency, bool withPreamp) {
        const std::complex<double> s(0., 2. * TMath::Pi() * 1e6 * frequency);
        std::complex<double> h = s * tau / std::pow(1. + s * tau, 3.) / (1. / std::sqrt(2.) / std::pow(1.5, 1.5));
        if (withPreamp) h /= 1. + s / (2. * TMath::Pi() * 3e8);
        return std::make_pair(20. * std::log10(std::abs(h)), std::arg(h) * TMath::RadToDeg() - (std::arg(h) > TMath::PiOver2() ? 360. : 0.));
      };
      TGraph gain, phase, gainModel, phaseModel;
      for (int i = 0; i <= 50; ++i) {
        const double frequency = 0.01 * std::pow(10., i / 10.);
        const auto [db, degrees] = response(frequency, true);
        gain.AddPoint(frequency, db + random.Gaus(0., 0.15));
        phase.AddPoint(frequency, degrees + random.Gaus(0., 1.));
      }
      for (int i = 0; i <= 500; ++i) {
        const double frequency = 0.01 * std::pow(10., i / 100.);
        const auto [db, degrees] = response(frequency, false);
        gainModel.AddPoint(frequency, db);
        phaseModel.AddPoint(frequency, degrees);
      }
      gain.Write(Form("gain_%dns", peaking));
      phase.Write(Form("phase_%dns", peaking));
      gainModel.Write(Form("gainModel_%dns", peaking));
      phaseModel.Write(Form("phaseModel_%dns", peaking));
    }
  }
  file.mkdir("link")->cd();
  {  // eye diagrams of the 2.56 Gb/s data link (NRZ, +-200 mV, PRBS7 pattern) at the end of copper cables of 1 to 10 m: the cable
    // is a low-pass filter (two stages, whose time constant grows with the length), so a bit leaks into the next ones (inter-symbol
    // interference) and the eye closes; random jitter of 6 ps on every edge and 4 mV noise; the waveform is cut into pieces of
    // 2 unit intervals (UI = 390.6 ps), each sample appears at its phase in the first and the second UI; the delay of the cable
    // is taken out, so that the eye crosses at 0 and 1
    constexpr double kUI = 1. / 2.56;  // ns
    constexpr int kSteps = 256, kKeep = 4;  // simulation steps per UI, every 4th is a sample
    std::vector<int> bits;
    for (int state = 0x7f; bits.size() < 127 * 30;) {  // PRBS7: x^7 + x^6 + 1
      const int bit = ((state >> 6) ^ (state >> 5)) & 1;
      state = ((state << 1) | bit) & 0x7f;
      bits.push_back(bit);
    }
    for (int length = 1; length <= 10; ++length) {
      TH2F eye(Form("eye_%dm", length), "", 128, -0.5, 1.5, 120, -300., 300.);
      eye.GetXaxis()->SetTitle("time (UI)");
      eye.GetYaxis()->SetTitle("differential voltage (mV)");
      eye.GetZaxis()->SetTitle("samples");
      const double tau = 0.015 + 0.0115 * length;  // ns, per filter stage
      const double decay = std::exp(-kUI / kSteps / tau);
      std::vector<double> jitter(bits.size());  // of the edge at the start of each bit, in UI
      for (auto& shift : jitter) shift = random.Gaus(0., 0.006 / kUI);
      double stage1 = -200., stage2 = -200.;
      for (size_t i = 1; i + 1 < bits.size(); ++i) {
        for (int k = 0; k < kSteps; ++k) {
          const double phase = (k + 0.5) / kSteps;  // within the bit, from its nominal start
          const int level = (phase < jitter[i]) ? bits[i - 1] : (phase - 1. >= jitter[i + 1]) ? bits[i + 1] : bits[i];
          const double input = level ? 200. : -200.;
          stage1 = input + (stage1 - input) * decay;
          stage2 = stage1 + (stage2 - stage1) * decay;
          if (i > 20 && k % kKeep == kKeep / 2) {
            const double delayed = phase - 1.68 * tau / kUI;  // the delay of the two filter stages to half the step
            const double u = delayed - std::floor(delayed + 0.5);  // in [-0.5, 0.5)
            const double voltage = stage2 + random.Gaus(0., 4.);
            eye.Fill(u, voltage);
            eye.Fill(u + 1., voltage);
          }
        }
      }
      eye.Write();
    }
  }
  file.mkdir("antenna")->cd();
  {  // the radiation pattern of an array of four patch antennas half a wavelength apart: the field of the array factor times the
    // pattern of one patch (cos theta to the front, a tenth to the back), normalised to its maximum; fed in phase the main lobe
    // points to the front, with phase steps it is steered by 30 deg (the side lobes grow); measured every 5 deg (TGraphPolar); the
    // front of the array is stored at the angle pi/2 (up), so that the lobes stay clear of the radial labels along the angle 0
    auto pattern = [](double theta, double steer) {
      const double psi = TMath::Pi() * (std::sin(theta) - std::sin(steer));
      const double array = std::abs(std::sin(0.5 * psi)) < 1e-12 ? 1. : std::abs(std::sin(2. * psi) / (4. * std::sin(0.5 * psi)));
      return array * std::max(std::cos(theta), 0.1);
    };
    auto up = [](double theta) { return std::fmod(2.5 * TMath::Pi() - theta, TMath::TwoPi()); };  // the stored angle, in [0, 2 pi)
    for (const auto& [name, steer] : std::vector<std::pair<std::string, double>>{{"broadside", 0.}, {"steered30", 30. * TMath::DegToRad()}}) {
      constexpr int kPoints = 72, kCurve = 721;
      double maximum = 0.;
      for (int i = 0; i < kCurve; ++i) maximum = std::max(maximum, pattern(i * TMath::TwoPi() / (kCurve - 1), steer));
      TGraphPolar measured(kPoints);
      for (int i = 0; i < kPoints; ++i) {
        const double theta = i * TMath::TwoPi() / kPoints, value = pattern(theta, steer) / maximum;
        measured.SetPoint(i, up(theta), std::max(0., value * random.Gaus(1., 0.04) + random.Gaus(0., 0.01)));
        measured.SetPointError(i, 0., 0.01 + 0.04 * value);
      }
      measured.Write(name.data());
      TGraphPolar curve(kCurve);  // closed: the last point is the first
      for (int i = 0; i < kCurve; ++i) {
        const double theta = i * TMath::TwoPi() / (kCurve - 1);
        curve.SetPoint(i, up(theta), pattern(theta, steer) / maximum);
      }
      curve.Write((name + "_model").data());
    }
  }
}

// --------------------------------------------------------------------------------------------------
// detector.root: the status of the cells of a calorimeter, the vertices of photon conversions and the two topologies of a V0 decay
// --------------------------------------------------------------------------------------------------
void WriteDetectorMaps()
{
  TFile file((kFolder + "detector.root").data(), "RECREATE");
  TRandom3 random(51);  // an own generator keeps all other example data unchanged

  // calorimeter cells, 96 columns along eta and 208 rows along phi: 1 good, 2 dead (no signal), 3 bad (noisy or off in energy)
  file.mkdir("calo")->cd();
  TH2F cells("cellStatus", ";cell column (#eta direction);cell row (#varphi direction)", 96, -0.5, 95.5, 208, -0.5, 207.5);
  for (int col = 1; col <= 96; ++col) {
    for (int row = 1; row <= 208; ++row) cells.SetBinContent(col, row, 1.);
  }
  auto block = [&](int col, int row, int width, int height, double status) {
    for (int c = col; c < std::min(col + width, 96); ++c) {
      for (int r = row; r < std::min(row + height, 208); ++r) cells.SetBinContent(c + 1, r + 1, status);
    }
  };
  for (int i = 0; i < 560; ++i) block(random.Integer(96), random.Integer(208), (random.Uniform() < 0.3) ? 2 : 1, 1, 3.);  // single bad cells and pairs
  for (int i = 0; i < 16; ++i) block(random.Integer(94), random.Integer(204), 2 + random.Integer(3), 2 + random.Integer(4), 3.);  // groups on one board
  for (int i = 0; i < 9; ++i) block(4 * random.Integer(24), 8 * random.Integer(26), 4, 8, 2.);  // readout boards without signal (4 x 8 cells)
  for (int i = 0; i < 30; ++i) block(random.Integer(96), random.Integer(208), 1, 1, 2.);
  cells.Write();

  // photon conversions: e+e- pairs whose vertex marks the material in the transverse plane, smeared by the vertex resolution
  file.mkdir("conversions")->cd();
  TH2F vertices("vertexXY", ";#it{V}_{x} (cm);#it{V}_{y} (cm);conversions", 400, -100., 100., 400, -100., 100.);
  auto fill = [&](double x, double y, double sigma) {
    const double vx = x + random.Gaus(0., sigma), vy = y + random.Gaus(0., sigma);
    if (std::hypot(vx, vy) < 90.) vertices.Fill(vx, vy);  // the acceptance of the conversion finder
  };
  auto ring = [&](double radius, double halfThickness, int n, double sigma) {
    for (int i = 0; i < n; ++i) {
      const double phi = random.Uniform(TMath::TwoPi()), r = radius + random.Uniform(-halfThickness, halfThickness);
      fill(r * std::cos(phi), r * std::sin(phi), sigma);
    }
  };
  auto staves = [&](double radius, int nStaves, double width, int n, double sigma) {  // flat ladders around the beam, tilted by 0.2 rad
    for (int i = 0; i < n; ++i) {
      const double phi = random.Integer(nStaves) * TMath::TwoPi() / nStaves, along = random.Uniform(-0.5, 0.5) * width;
      fill(radius * std::cos(phi) - along * std::sin(phi + 0.2), radius * std::sin(phi) + along * std::cos(phi + 0.2), sigma);
    }
  };
  for (int i = 0; i < 1000000; ++i) {  // the gas: a few conversions everywhere
    const double r = 90. * std::sqrt(random.Uniform()), phi = random.Uniform(TMath::TwoPi());
    fill(r * std::cos(phi), r * std::sin(phi), 0.);
  }
  ring(1.9, 0.05, 300000, 0.3);  // beam pipe
  for (const auto& [radius, nStaves] : std::vector<std::pair<double, int>>{{2.3, 12}, {3.1, 16}, {3.9, 20}}) staves(radius, nStaves, 1.5, 100000, 0.3);  // inner layers
  for (const auto& [radius, nStaves] : std::vector<std::pair<double, int>>{{19.6, 24}, {24.5, 30}, {34.4, 42}, {39.3, 48}}) staves(radius, nStaves, 5.5, 200000, 0.6);  // outer layers
  ring(45.5, 0.3, 150000, 0.8);  // the cylinder holding the outer layers
  for (int i = 0; i < 60000; ++i) fill(((random.Uniform() < 0.5) ? -1. : 1.) * random.Uniform(47.5, 49.), random.Uniform(-22., 22.), 0.6);  // its support rails
  ring(61., 0.4, 150000, 1.);  // field cage of the inner tracker
  ring(78., 1.2, 450000, 1.2);  // inner containment vessel of the TPC
  for (int rod = 0; rod < 18; ++rod) {  // its field cage rods, one per sector
    const double phi = (rod + 0.5) * 20. * TMath::DegToRad();
    for (int i = 0; i < 6000; ++i) fill(82.5 * std::cos(phi), 82.5 * std::sin(phi), 1.2);
  }
  ring(85.5, 0.5, 120000, 1.2);  // the inner field cage of the TPC
  vertices.Write();

  // a V0 decaying 27 cm from the primary vertex; its daughters bend in the magnetic field (radius 70 cm), the positive one clockwise:
  // a cowboy has them bending towards each other (they cross again), a sailor away from each other
  file.mkdir("v0")->cd();
  const double decayX = 24., decayY = 12., flight = std::atan2(decayY, decayX), opening = 25. * TMath::DegToRad(), radius = 70.;
  auto daughter = [&](const char* name, double charge, double angle) {
    TGraph track;
    for (double s = 0.; s <= 90.; s += 1.) {
      const double phi = angle - charge * s / radius;
      track.AddPoint(decayX + radius / charge * (std::sin(angle) - std::sin(phi)), decayY + radius / charge * (std::cos(phi) - std::cos(angle)));
    }
    track.Write(name);
  };
  daughter("cowboy_pos", 1., flight + opening);
  daughter("cowboy_neg", -1., flight - opening);
  daughter("sailor_pos", 1., flight - opening);
  daughter("sailor_neg", -1., flight + opening);
}

// --------------------------------------------------------------------------------------------------
// spectra.root (energyScan/): charged-particle spectra at many collision energies, a model and measurements at some of them
// --------------------------------------------------------------------------------------------------
void WriteEnergyScan()
{
  TFile file((kFolder + "spectra.root").data(), "UPDATE");
  TRandom3 random(52);
  file.mkdir("energyScan")->cd();
  const std::vector<std::pair<std::string, double>> energies = {{"1.5", 1.5}, {"2.76", 2.76}, {"5.02", 5.02}, {"5.36", 5.36}, {"7", 7.}, {"8", 8.},
                                                                {"9.62", 9.62}, {"13", 13.}, {"13.6", 13.6}, {"14", 14.}, {"20", 20.}, {"27", 27.}};
  const std::set<std::string> measured = {"2.76", "5.02", "7", "8", "13"};
  for (const auto& [tag, sqrtS] : energies) {
    // a Tsallis spectrum, harder and higher at higher energy: dN / (dpT deta) per event
    TF1 model(("model_" + tag).data(), "[0] * x * pow(1 + (sqrt(x * x + 0.0195) - 0.1396) / ([1] * [2]), -[1])", 0.08, 50.);
    const double n = 7.6 - 0.55 * std::log(sqrtS);
    model.SetParameters(1.6 * std::pow(sqrtS, 0.11) * (n - 1.) * (n - 2.) / (n * 0.105 * (n * 0.105 + (n - 2.) * 0.14)), n, 0.105);
    model.SetNpx(200);
    model.Write();
    if (!measured.count(tag)) continue;
    TGraphErrors data;
    data.SetName(("data_" + tag).data());
    for (double pt = 0.17; pt < 10.; pt *= 1.12) {
      const double relError = 0.02 + 0.006 * pt;  // grows with pT, where the statistics run out
      const int i = data.GetN();
      data.SetPoint(i, pt, model.Eval(pt) * (1. + random.Gaus(0., relError)));
      data.SetPointError(i, 0., model.Eval(pt) * relError);
    }
    data.Write();
  }
  // the key of the colours: one cell per energy, labelled with it
  TH2F key("key", ";;#sqrt{#it{s}} (TeV)", 1, 0., 1., energies.size(), 0., energies.size());
  for (size_t i = 0; i < energies.size(); ++i) {
    key.SetBinContent(1, i + 1, i + 1.);
    key.GetYaxis()->SetBinLabel(i + 1, energies[i].first.data());
  }
  key.Write();
}

// --------------------------------------------------------------------------------------------------
// heavyion.root (strangeness/): yields of identified hadrons relative to pions against the multiplicity, in six collision systems
// --------------------------------------------------------------------------------------------------
void WriteStrangeness()
{
  TFile file((kFolder + "heavyion.root").data(), "UPDATE");
  TRandom3 random(53);
  file.mkdir("strangeness")->cd();
  // the systems and the range of their mean charged-particle multiplicity per unit of pseudorapidity
  const std::vector<std::tuple<std::string, double, double, int>> systems = {{"pp7", 3., 21., 10}, {"pp13", 2.5, 26., 10}, {"pPb5", 4.5, 45., 7},
                                                                             {"pPb8", 5., 60., 7}, {"XeXe", 30., 1150., 9}, {"PbPb", 18., 1900., 10}};
  // the ratio at high multiplicity and the fraction of it at low multiplicity: strangeness is enhanced with the multiplicity, the
  // more strange quarks the hadron has the more; the phi (hidden strangeness) and the proton stay nearly flat
  const std::vector<std::tuple<std::string, double, double>> species = {{"proton", 0.047, 0.95}, {"K0S", 0.067, 0.85}, {"Lambda", 0.026, 0.6},
                                                                       {"phi", 0.0185, 0.8}, {"Xi", 0.0045, 0.45}, {"Omega", 0.0007, 0.3}};
  for (const auto& [name, saturation, lowFraction] : species) {
    for (const auto& [system, low, high, n] : systems) {
      TGraphErrors ratio;
      ratio.SetName((name + "_" + system).data());
      for (int i = 0; i < n; ++i) {
        const double mult = low * std::pow(high / low, i / (n - 1.));
        const double value = saturation * (1. - (1. - lowFraction) * std::exp(-mult / 14.));
        const double relError = 0.04 + ((name == "Omega" || name == "Xi") ? 0.04 : 0.) + ((i == 0) ? 0.03 : 0.);
        ratio.SetPoint(i, mult, value * (1. + random.Gaus(0., 0.5 * relError)));
        ratio.SetPointError(i, 0., value * relError);
      }
      ratio.Write();
    }
  }
}

// --------------------------------------------------------------------------------------------------
// detector.root (pid/): efficiencies of pions against pT, from tracking over the match to the time-of-flight layers to the identification
// --------------------------------------------------------------------------------------------------
void WritePIDEfficiency()
{
  TFile file((kFolder + "detector.root").data(), "UPDATE");
  TRandom3 random(54);
  file.mkdir("pid")->cd();
  // smooth steps in log(pT): rising at low, falling at high
  auto rise = [](double pt, double at, double width) { return 1. / (1. + std::exp(-std::log(pt / at) / width)); };
  auto fall = [&](double pt, double at, double width) { return 1. - rise(pt, at, width); };
  auto tracked = [&](double pt) { return 0.97 * rise(pt, 0.075, 0.18); };
  auto matched = [&](double pt) { return 0.86 * rise(pt, 0.28, 0.12) * tracked(pt); };  // the track must reach the outer layers in the field
  // pions told apart from kaons by 3 sigma: the inner time of flight at low pT, the outer one up to 2.5 GeV/c, the RICH above
  auto identified = [&](double pt) {
    const double innerTOF = 0.8 * tracked(pt) * rise(pt, 0.1, 0.1) * fall(pt, 0.75, 0.1);
    const double outerTOF = 0.95 * matched(pt) * fall(pt, 2.6, 0.08);
    const double rich = 0.9 * tracked(pt) * rise(pt, 2.0, 0.06) * fall(pt, 11., 0.1);
    return std::pow(std::pow(innerTOF, 8) + std::pow(outerTOF, 8) + std::pow(rich, 8), 1. / 8.);  // the best detector, smoothly handed over
  };
  const std::vector<std::pair<std::string, std::function<double(double)>>> steps = {{"tracked", tracked}, {"matched", matched}, {"identified", identified}};
  for (const auto& [name, eff] : steps) {
    TGraphAsymmErrors graph;
    graph.SetName(name.data());
    for (double pt = 0.045; pt < 25.; pt *= 1.27) {
      const double value = eff(pt);
      const double error = 0.004 + 0.012 * std::sqrt(value * (1. - value));  // binomial-like: largest on the slopes
      const double measured = std::clamp(value + random.Gaus(0., 0.5 * error), 0., 1.);
      const int i = graph.GetN();
      graph.SetPoint(i, pt, measured);
      graph.SetPointError(i, 0., 0., std::min(error, measured), std::min(error, 1. - measured));
    }
    graph.Write();
  }
}

// --------------------------------------------------------------------------------------------------
// qcd.root: final results of a pp analysis with statistical and systematic uncertainties, and the theory they are compared to
// --------------------------------------------------------------------------------------------------
void WriteQCD()
{
  TFile file((kFolder + "qcd.root").data(), "RECREATE");
  TRandom3 random(55);
  // a measurement: the points (statistical errors) and the same points with the systematic ones, x errors as wide as the bin
  auto writeResult = [&](const std::string& name, const std::vector<double>& x, const std::vector<double>& halfWidth, const std::function<double(double)>& value,
                         const std::function<double(double)>& relStat, const std::function<double(double)>& relSyst, double xShift = 0.) {
    TGraphErrors stat, syst;
    stat.SetName((name + "_stat").data());
    syst.SetName((name + "_syst").data());
    for (size_t i = 0; i < x.size(); ++i) {
      const double truth = value(x[i]);
      const double measured = truth * (1. + random.Gaus(0., relStat(x[i])));
      stat.SetPoint(i, x[i] + xShift, measured);
      stat.SetPointError(i, 0., measured * relStat(x[i]));
      syst.SetPoint(i, x[i] + xShift, measured);
      syst.SetPointError(i, halfWidth[i], measured * relSyst(x[i]));
    }
    stat.Write();
    syst.Write();
  };

  // two-particle correlation functions in Delta phi: a dip at small angles, the away side at pi; deeper and higher for heavier particles and higher pT
  file.mkdir("correlations")->cd();
  {
    const int nBins = 24;
    const double width = 2. * TMath::Pi() / nBins;
    std::vector<double> x, halfWidth;
    for (int i = 0; i < nBins; ++i) {
      x.push_back(-0.5 * TMath::Pi() + (i + 0.5) * width);
      halfWidth.push_back(0.5 * width);
    }
    // amplitude of the cos term, its second harmonic, a small near-side peak
    const std::vector<std::tuple<std::string, double, double, double, double>> samples = {
      {"pp", 0.16, -0.01, 0.03, 0.009}, {"dp", 0.245, -0.022, 0., 0.011}, {"dp_lowPt", 0.16, -0.02, 0.01, 0.012}, {"dp_highPt", 0.30, -0.02, 0., 0.013}};
    for (const auto& [name, a1, a2, peak, stat] : samples) {
      auto value = [&, a1 = a1, a2 = a2, peak = peak](double dphi) { return 1.01 - a1 * std::cos(dphi) - a2 * std::cos(2. * dphi) + peak * std::exp(-0.5 * dphi * dphi / 0.09); };
      writeResult(name, x, halfWidth, value, [stat = stat](double) { return stat; }, [](double) { return 0.022; });
    }
  }

  // the pi0 cross section from 0.4 to 40 GeV/c, a Tsallis fit to it, NLO calculations with three sets of parton distribution and fragmentation
  // functions (bands: scale variations) and three event generators
  file.mkdir("neutralMesons")->cd();
  {
    const std::vector<double> edges = {0.4, 0.5, 0.6, 0.7, 0.8, 1., 1.2, 1.4, 1.6, 1.8, 2., 2.2, 2.4, 2.6, 2.8, 3., 3.3, 3.6, 4., 4.5, 5., 5.5, 6., 7., 8., 10., 12., 14., 16., 20., 25., 30., 40.};
    std::vector<double> x, halfWidth;
    for (size_t i = 0; i + 1 < edges.size(); ++i) {
      x.push_back(0.5 * (edges[i] + edges[i + 1]));
      halfWidth.push_back(0.5 * (edges[i + 1] - edges[i]));
    }
    // E d^3 sigma / dp^3 in pb GeV^-2 c^3
    TF1 fit("pi0_fit", "[0] * pow(1. + (sqrt(x * x + 0.135 * 0.135) - 0.135) / ([1] * [2]), -[1])", 0.3, 50.);
    fit.SetParameters(4.2e10, 6.45, 0.158);
    fit.SetNpx(500);
    fit.SetTitle("Tsallis fit");
    writeResult("pi0", x, halfWidth, [&](double pt) { return fit.Eval(pt); }, [](double pt) { return 0.012 + 0.0035 * pt; },
                [](double pt) { return 0.055 + 0.0018 * pt + 0.03 / pt; });
    fit.Write();
    auto logStep = [](double pt, double low, double high) { return low + (high - low) * std::log(pt / 1.5) / std::log(30. / 1.5); };
    // the central NLO / fit and the relative scale uncertainty, all at 1.5 and at 30 GeV/c
    const std::vector<std::tuple<std::string, double, double, double, double>> nlo = {
      {"nlo_A", 1.45, 1.12, 0.32, 0.14}, {"nlo_B", 1.22, 0.98, 0.28, 0.12}, {"nlo_C", 1.06, 0.88, 0.26, 0.11}};
    for (const auto& [name, low, high, uncLow, uncHigh] : nlo) {
      TGraphAsymmErrors band;
      band.SetName(name.data());
      for (double pt = 1.5; pt < 41.; pt *= 1.08) {
        const double central = fit.Eval(pt) * logStep(pt, low, high);
        const double rel = logStep(pt, uncLow, uncHigh);
        const int i = band.GetN();
        band.SetPoint(i, pt, central);
        band.SetPointError(i, 0., 0., central * 0.8 * rel, central * rel);  // larger upwards, as a lower scale raises the cross section
      }
      band.Write();
    }
    const std::vector<std::pair<std::string, std::function<double(double)>>> generators = {
      {"generator_A", [](double pt) { return 1. + 0.12 * std::cos(1.6 * std::log(pt / 0.6)) * std::exp(-0.15 * std::log(pt)); }},
      {"generator_B", [](double pt) { return 0.82 + 0.12 * std::log(pt); }},
      {"generator_C", [](double pt) { return 1.18 - 0.14 * std::log(pt) + 0.02 * std::log(pt) * std::log(pt); }}};
    for (const auto& [name, ratio] : generators) {
      TGraph curve;
      curve.SetName(name.data());
      for (double pt = 0.4; pt < 41.; pt *= 1.12) curve.SetPoint(curve.GetN(), pt, fit.Eval(pt) * ratio(pt));
      curve.Write();
    }

    // eta/pi0 against the momentum fraction z of the jet carried by the meson, in four bins of jet pT, and an event generator for each
    const std::vector<double> zEdges = {0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 1.};
    std::vector<double> z, zHalfWidth;
    for (size_t i = 0; i + 1 < zEdges.size(); ++i) {
      z.push_back(0.5 * (zEdges[i] + zEdges[i + 1]));
      zHalfWidth.push_back(0.008);  // narrow boxes: the four classes are drawn side by side
    }
    const std::vector<std::string> jetPt = {"10", "20", "40", "60"};
    for (size_t j = 0; j < jetPt.size(); ++j) {
      auto ratio = [j](double zz) { return 0.36 + 0.055 * j + 0.17 * (zz - 0.1) - 0.05 * (zz - 0.1) * (zz - 0.1); };
      writeResult("etaToPi0_jetPt" + jetPt[j], z, zHalfWidth, ratio, [](double zz) { return 0.012 + 0.025 * zz * zz; }, [](double) { return 0.035; }, -0.03 + 0.02 * j);
      TGraph generator;
      generator.SetName(("generator_jetPt" + jetPt[j]).data());
      for (double zz = 0.1; zz <= 1.0001; zz += 0.01) generator.SetPoint(generator.GetN(), zz, ratio(zz) - 0.03 + 0.04 * (zz - 0.1));
      generator.Write();
    }
  }

  // fragmentation functions z D(z) into charged hadrons at Q = 10 GeV for five partons at three orders of perturbation theory
  file.mkdir("fragmentation")->cd();
  {
    // normalisation, power at small z, power of (1 - z)
    const std::vector<std::tuple<std::string, double, double, double>> partons = {
      {"g", 1.9, 0.75, 4.2}, {"u", 1.05, 0.38, 1.75}, {"d", 0.98, 0.38, 1.9}, {"s", 1.2, 0.45, 2.2}, {"c", 3.6, 1.15, 3.1}};
    // NLO and NNLO relative to LO: lower at small, higher at large z; the relative uncertainty of each order
    auto kNLO = [](double zz) { return 0.98 + 0.07 * std::log10(zz) + 0.2 * zz * zz; };
    auto kNNLO = [&](double zz) { return kNLO(zz) * (1. + 0.025 * std::log10(zz) + 0.04 * zz * zz); };
    auto relUnc = [](double zz, double base) { return base * (1. + 0.25 * std::pow(std::log10(zz) + 1., 2) + 2.5 * std::pow(zz, 4)); };
    for (const auto& [name, norm, alpha, beta] : partons) {
      auto lo = [norm = norm, alpha = alpha, beta = beta](double zz) { return norm * std::pow(zz, alpha) * std::pow(1. - zz, beta); };
      const std::vector<std::tuple<std::string, std::function<double(double)>, double>> orders = {
        {"LO", [](double) { return 1.; }, 0.11}, {"NLO", kNLO, 0.055}, {"NNLO", kNNLO, 0.03}};
      for (const auto& [order, factor, base] : orders) {
        TGraphAsymmErrors band;
        TGraph central;
        band.SetName((name + "_" + order).data());
        central.SetName((name + "_" + order + "_central").data());
        for (double zz = 0.01; zz < 0.951; zz *= 1.1) {
          const double value = lo(zz) * factor(zz);
          const int i = band.GetN();
          band.SetPoint(i, zz, value);
          band.SetPointError(i, 0., 0., value * relUnc(zz, base), value * relUnc(zz, base));
          central.SetPoint(i, zz, value);
        }
        band.Write();
        if (order != "NNLO") central.Write();
      }
    }
  }
}

// --------------------------------------------------------------------------------------------------
// logo.png
// --------------------------------------------------------------------------------------------------
void WriteLogo()
{
  TCanvas canvas("logo", "", 600, 200);
  canvas.SetFillColor(kAzure + 3);
  canvas.SetMargin(0., 0., 0., 0.);
  canvas.Draw();
  TEllipse ring(0.15, 0.5, 0.11, 0.33);
  ring.SetFillStyle(0);
  ring.SetLineColor(kOrange - 3);
  ring.SetLineWidth(8);
  ring.Draw();
  TEllipse core(0.15, 0.5, 0.035, 0.105);
  core.SetFillColor(kOrange - 3);
  core.SetLineColor(kOrange - 3);
  core.Draw();
  TLatex name(0.3, 0.5, "#bf{EXAMPLE} EXPERIMENT");
  name.SetNDC();
  name.SetTextAlign(12);
  name.SetTextColor(kWhite);
  name.SetTextFont(42);
  name.SetTextSize(0.2);
  name.Draw();
  canvas.SaveAs((kFolder + "logo.png").data());
}
}  // namespace

void generateExampleData()
{
  gRandom = new TRandom3(42);
  gSystem->mkdir(kFolder.data(), true);

  auto ptData = PtSpectrumFunc("ptData", 3.06268642);
  auto ptMC = PtSpectrumFunc("ptMC", 3.25);
  auto multData = MultiplicityFunc("multData", 16.94642265);
  auto multMC = MultiplicityFunc("multMC", 15.5);

  WriteHiggs();
  WriteSpectra(*ptData, *ptMC, *multData, *multMC);
  WriteAnalysisResults(false, *ptData);
  WriteAnalysisResults(true, *ptMC);
  WriteTracks(*ptData);
  WriteTPC();
  WriteTables(*ptData);
  WriteDimuon();
  WriteJets();
  WriteHeavyIon(*ptData);
  WriteDecays();
  WriteML();
  WriteMedical();
  WriteAtomic();
  WriteAccelerator();
  WriteOtherFields();
  WriteFlowAndMeanPt();
  WriteNuclear();
  WriteNeutrino();
  WriteSearches();
  WriteNeutronStars();
  WriteCorrelations();
  WriteBiophysics();
  WriteTheory();
  WriteAstronomy();
  WriteGammaRaySky();
  WriteClimate();
  WriteTriggerEfficiency();
  WriteTimeline();
  WriteClustering();
  WriteMixtureDensity();
  WriteElectronics();
  WriteDetectorMaps();
  WriteEnergyScan();
  WriteStrangeness();
  WritePIDEfficiency();
  WriteQCD();
  WriteLogo();
}

cask "saltor" do
  version "0.1.0"
  sha256 :no_check

  url "https://github.com/saltor-app/saltor/releases/download/v#{version}/Saltor.app.zip"
  name "Saltor"
  desc "Japanese word-level cursor navigation (Option + Left/Right) for macOS"
  homepage "https://github.com/saltor-app/saltor"

  depends_on macos: ">= :sonoma"
  depends_on arch: :arm64

  app "Saltor.app"

  zap trash: [
    "~/Library/Preferences/local.saltor.Cursor.plist",
  ]

  caveats <<~EOS
    Saltor requires Accessibility permission to move the cursor across apps:
      System Settings -> Privacy & Security -> Accessibility -> Saltor

    Because releases are ad-hoc signed (not notarized), install with:
      brew install --cask --no-quarantine saltor-app/tap/saltor
    or remove the quarantine attribute after installation:
      xattr -dr com.apple.quarantine /Applications/Saltor.app
  EOS
end

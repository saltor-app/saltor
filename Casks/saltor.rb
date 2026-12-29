cask "saltor" do
  version "0.1.0"
  sha256 "94b7568180347990baea7540facee7b985a27c5f8f0e52ca73c6db37bf7c6bc7"

  url "https://github.com/saltor-app/saltor/releases/download/v#{version}/Saltor.app.zip"
  name "Saltor"
  desc "Move the cursor by Japanese words with Option and the arrow keys"
  homepage "https://saltor-app.github.io/saltor/"

  depends_on macos: ">= :sonoma"
  depends_on arch: :arm64

  app "Saltor.app"

  zap trash: [
    "~/Library/Preferences/local.saltor.Cursor.plist",
  ]

  caveats <<~EOS
    Saltor is ad-hoc signed and has not been notarized by Apple.
    Open Saltor and allow it in System Settings > Privacy & Security > Accessibility.
    Setup instructions: https://github.com/saltor-app/saltor#macの初期設定
  EOS
end

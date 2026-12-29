// swift-tools-version: 5.9
import PackageDescription
import Foundation

let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
let library = root.appendingPathComponent("Segmenter/target/release").path
let package = Package(
    name: "Saltor",
    platforms: [.macOS(.v14)],
    targets: [
        .target(name: "CSegmenter"),
        .target(name: "Navigation", dependencies: ["CSegmenter"], linkerSettings: [
            .unsafeFlags(["-L", library]), .linkedLibrary("saltor_segmenter")
        ]),
        .testTarget(name: "NavigationTests", dependencies: ["Navigation"],
                    resources: [.copy("Fixtures")])
    ]
)
#if os(macOS)
package.targets.append(.target(name: "InputSource", linkerSettings: [.linkedFramework("Carbon")]))
package.targets.append(.executableTarget(name: "Saltor", dependencies: ["Navigation", "InputSource"]))
#endif

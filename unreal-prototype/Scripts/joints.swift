import Foundation
import ImageIO
import Vision

// Read the same 30 Hz filmstrips as the review, with the impact frame at index 30.
for path in CommandLine.arguments.dropFirst() {
    let url = URL(fileURLWithPath: path)
    guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
          let sheet = CGImageSourceCreateImageAtIndex(source, 0, nil),
          sheet.width == 6400, sheet.height == 2160 else { fatalError("Invalid sheet: \(path)") }
    var frames = [[[String: Any]]]()
    for n in 0..<60 {
        let rect = CGRect(x: n % 10 * 640, y: n / 10 * 360, width: 640, height: 360)
        let request = VNDetectHumanBodyPoseRequest()
        try VNImageRequestHandler(cgImage: sheet.cropping(to: rect)!).perform([request])
        let people = try (request.results ?? []).map { try $0.recognizedPoints(.all) }
        func height(_ points: [VNHumanBodyPoseObservation.JointName: VNRecognizedPoint]) -> CGFloat {
            let y = points.values.filter { $0.confidence >= 0.4 }.map { $0.location.y }
            return (y.max() ?? 0) - (y.min() ?? 0)
        }
        let body = people.max { height($0) < height($1) } ?? [:]
        frames.append(height(body) < 0.3 ? [] : body.compactMap { key, p -> [String: Any]? in
            guard p.confidence >= 0.4 else { return nil }
            return ["joint": key.rawValue.rawValue, "x": p.location.x * 640,
                    "y": (1 - p.location.y) * 360, "confidence": p.confidence]
        })
    }
    let data = try JSONSerialization.data(withJSONObject: frames, options: [.sortedKeys])
    try data.write(to: url.deletingPathExtension().appendingPathExtension("joints.json"))
    print(path, frames.filter { !$0.isEmpty }.count, "frames with a foreground pose")
}

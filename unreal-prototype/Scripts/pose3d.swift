import Foundation
import Vision
import ImageIO

for path in CommandLine.arguments.dropFirst() {
    let url = URL(fileURLWithPath: path)
    guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
          let sheet = CGImageSourceCreateImageAtIndex(source, 0, nil),
          sheet.width == 6400, sheet.height == 2160 else { fatalError(path) }
    var frames = [[String: [Float]]]()
    let request = VNDetectHumanBodyPose3DRequest()
    for n in 0..<60 {
        let rect = CGRect(x: n % 10 * 640, y: n / 10 * 360, width: 640, height: 360)
        var joints = [String: [Float]]()
        try VNImageRequestHandler(cgImage: sheet.cropping(to: rect)!).perform([request])
        if let body = request.results?.first {
            for name in body.availableJointNames {
                let p = try (body.cameraOriginMatrix * body.recognizedPoint(name).position).columns.3
                let uv = try body.pointInImage(name)
                joints[name.rawValue.rawValue] = [p.x,p.y,p.z,Float(uv.x)*640,(1-Float(uv.y))*360]
            }
        }
        frames.append(joints)
    }
    let data = try JSONSerialization.data(withJSONObject: frames, options: [.sortedKeys])
    try data.write(to: url.deletingPathExtension().appendingPathExtension("3d.json"))
    print(path, frames.filter { !$0.isEmpty }.count)
}

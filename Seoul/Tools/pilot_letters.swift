// Convert the supplied public place names to planar contours for local signs.
// CoreText supplies the installed typefaces. No font files are distributed.
import Foundation
import CoreGraphics
import CoreText

func contours(_ value:String,_ face:String,_ tracking:CGFloat) -> [[[Double]]] {
    let font=CTFontCreateWithName(face as CFString,128,nil)
    let units=Array(value.utf16)
    var glyphs=[CGGlyph](repeating:0,count:units.count)
    precondition(CTFontGetGlyphsForCharacters(font,units,&glyphs,units.count))
    var paths=[[[Double]]](), points=[[Double]](), pen=CGFloat(0)
    for item in glyphs {
        var code=item
        defer { pen += CTFontGetAdvancesForGlyphs(font,.horizontal,&code,nil,1)+tracking }
        guard let cg=CTFontCreatePathForGlyph(font,item,nil) else { continue }
        var here=CGPoint.zero
        func emit(_ v:CGPoint) { points.append([Double(v.x+pen),Double(v.y)]) }
        func finish() {
            if points.count>=3 { paths.append(points) }
            points=[]
        }
        cg.applyWithBlock { ptr in
            let seg=ptr.pointee
            let p=seg.points
            switch seg.type {
            case .moveToPoint: finish();here=p[0];emit(here)
            case .addLineToPoint: here=p[0];emit(here)
            case .addQuadCurveToPoint,.addCurveToPoint:
                let cubic=seg.type == .addCurveToPoint
                let end=p[cubic ? 2 : 1]
                for j in 1...10 {
                    let t=CGFloat(j)/10.0,s=1-t
                    let a=cubic ? s*s*s : s*s, b=cubic ? 3*t*s*s : 2*s*t
                    let c=cubic ? 3*t*t*s : 0, d=cubic ? t*t*t : t*t
                    let x=here.x*a+p[0].x*b+p[1].x*c+end.x*d
                    let y=here.y*a+p[0].y*b+p[1].y*c+end.y*d
                    emit(CGPoint(x:x,y:y))
                }
                here=end
            case .closeSubpath: finish()
            @unknown default: fatalError("Unknown shape")
            }
        }
        finish()
    }
    return paths
}
let lines = Array(CommandLine.arguments.dropFirst())
let names = (lines.isEmpty ? ["연세대학교","YONSEI UNIVERSITY"] : lines).map { name in
    if name == "YONSEI UNIVERSITY" { return contours(name,"TimesNewRomanPS-BoldMT",5) }
    if name.unicodeScalars.allSatisfy({ $0.isASCII }) { return contours(name,"HelveticaNeue-Bold",4) }
    return contours(name,"AppleSDGothicNeo-Bold",7)
}
FileHandle.standardOutput.write(try JSONEncoder().encode(names))


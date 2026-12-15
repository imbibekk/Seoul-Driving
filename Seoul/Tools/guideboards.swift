import Foundation
import CoreGraphics
import CoreText
import ImageIO
let labels=try! String(contentsOfFile:CommandLine.arguments[1],encoding:.utf8).split(separator:"\n")
precondition(labels.count==64)
let c=CGContext(data:nil,width:4096,height:4096,bitsPerComponent:8,bytesPerRow:4096*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
func tint(_ r:CGFloat,_ g:CGFloat,_ b:CGFloat){
 c.setFillColor(red:r,green:g,blue:b,alpha:1)
 c.setStrokeColor(red:r,green:g,blue:b,alpha:1)
}
func legend(_ str:String,_ fontName:String,_ maxWidth:CGFloat,_ height:CGFloat,_ cx:CGFloat,_ cy:CGFloat){
 let font=CTFontCreateWithName(fontName as CFString,110,nil)
 let chars=Array(str.utf16)
 var glyphs=Array(repeating:CGGlyph(),count:chars.count)
 precondition(CTFontGetGlyphsForCharacters(font,chars,&glyphs,chars.count))
 let shape=CGMutablePath()
 var x=CGFloat(0)
 for item in glyphs{
  var glyph=item
  if let p=CTFontCreatePathForGlyph(font,glyph,nil){
   shape.addPath(p,transform:CGAffineTransform(translationX:x,y:0))
  }
  x+=CTFontGetAdvancesForGlyphs(font,.horizontal,&glyph,nil,1)+(height>80 ? 13 : 2)
 }
 let b=shape.boundingBoxOfPath
 c.saveGState()
 c.translateBy(x:cx,y:cy)
 let sy=height/b.height
 c.scaleBy(x:min(maxWidth/b.width,sy),y:sy)
 c.translateBy(x:-b.midX,y:-b.midY)
 c.addPath(shape);c.fillPath(using:.evenOdd);c.restoreGState()
}
tint(0.026,0.344,0.241)
c.fill(CGRect(x:0,y:0,width:4096,height:4096))
for (i,s) in labels.enumerated(){
 let words=s.split(separator:"\t")
 c.saveGState()
 c.translateBy(x:CGFloat(i%4)*1024,y:CGFloat(15-i/4)*256)
 tint(0.972,0.975,0.934)
 c.setLineWidth(7)
 c.addPath(CGPath(roundedRect:CGRect(x:14,y:12,width:996,height:232),cornerWidth:18,cornerHeight:18,transform:nil))
 c.strokePath()
 c.move(to:CGPoint(x:107,y:211))
 for p in [(44,135),(85,152),(85,45),(129,45),(129,152),(170,135)]{c.addLine(to:CGPoint(x:p.0,y:p.1))}
 c.closePath();c.fillPath()
 legend(String(words[0]),"AppleSDGothicNeo-Bold",755,107,580,168)
 legend(String(words[1]),"Arial-BoldMT",776,58,580,67)
 c.restoreGState()
}
let dst=CGImageDestinationCreateWithURL(URL(fileURLWithPath:CommandLine.arguments[2]) as CFURL,"public.png" as CFString,1,nil)!
CGImageDestinationAddImage(dst,c.makeImage()!,nil)
precondition(CGImageDestinationFinalize(dst))

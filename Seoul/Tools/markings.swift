// Offline original vector game masks in a 4 by 8 sheet. Red is reflective paint,
// green marks the speed ring and blue carries the relief of ironwork.
import Foundation
import CoreGraphics
import CoreText
import ImageIO
let c = CGContext(data:nil,width:1024,height:4096,bitsPerComponent:8,bytesPerRow:4096,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
func color(_ r: CGFloat,_ g: CGFloat,_ b: CGFloat){
 c.setFillColor(red:r,green:g,blue:b,alpha:1)
 c.setStrokeColor(red:r,green:g,blue:b,alpha:1)
}
func path(_ pts:[(Int,Int)],_ pen:CGFloat=0){
 c.beginPath()
 for (j,p) in pts.enumerated(){
  let a=CGPoint(x:p.0,y:p.1)
  if j==0 {c.move(to:a)}else{c.addLine(to:a)}
 }
 c.closePath()
 if pen==0 {c.fillPath()}else{c.setLineWidth(pen);c.strokePath()}
}
color(0,0,0)
c.fill(CGRect(x:0,y:0,width:1024,height:4096))
let font = CTFontCreateWithName("DINAlternate-Bold" as CFString,128,nil)
for i in 0..<32 {
 c.saveGState()
 c.translateBy(x:CGFloat(i%4)*256,y:CGFloat(7-i/4)*512)
 color(1,0,0)
 if i==0 {
  path([(114,28),(142,28),(142,333),(181,333),(128,484),(75,333),(114,333)])
 }else if i==1{
  path([(128,39),(195,256),(128,473),(61,256)],14)
 }else if i<23{
  color(0,1,0);c.setLineWidth(19)
  c.strokeEllipse(in:CGRect(x:22,y:47,width:212,height:418))
  let str=String(i*5)
  var chars=Array(str.utf16),glyphs=Array(repeating:CGGlyph(),count:chars.count)
  CTFontGetGlyphsForCharacters(font,&chars,&glyphs,chars.count)
  let text = CGMutablePath()
  for (j,g) in glyphs.enumerated(){
   if let p = CTFontCreatePathForGlyph(font,g,nil) {text.addPath(p,transform:CGAffineTransform(translationX:CGFloat(j)*79,y:0))}
  }
  let b=text.boundingBoxOfPath
  color(1,0,0);c.translateBy(x:128,y:256);c.scaleBy(x:151/b.width,y:211/b.height)
  c.translateBy(x:-b.midX,y:-b.midY);c.addPath(text);c.fillPath(using:.evenOdd)
 }else if i==24{
  c.translateBy(x:128,y:256);c.scaleBy(x:1,y:2)
  for (r,a) in [(118,0.11),(111,0.83),(105,0.19),(99,0.63),(90,0.26)]{
   color(0,0,a);c.fillEllipse(in:CGRect(x:-r,y:-r,width:2*r,height:2*r))
  }
  for ring in 1...5{
   let n=ring*7
   for j in 0..<n{
    c.saveGState();c.rotate(by:CGFloat(j)*2*CGFloat.pi/CGFloat(n)+CGFloat(ring)*0.4)
    color(0,0,0.73);c.fill(CGRect(x:-5,y:ring*15,width:10,height:9));c.restoreGState()
   }
  }
 }
 c.restoreGState()
}
let url=URL(fileURLWithPath:CommandLine.arguments[1])
let dst=CGImageDestinationCreateWithURL(url as CFURL,"public.png" as CFString,1,nil)!
CGImageDestinationAddImage(dst,c.makeImage()!,nil)
precondition(CGImageDestinationFinalize(dst))

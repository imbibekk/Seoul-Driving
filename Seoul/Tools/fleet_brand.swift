import Foundation
import CoreGraphics
import CoreText
import ImageIO
let c=CGContext(data:nil,width:1024,height:512,bitsPerComponent:8,bytesPerRow:1024*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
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
tint(0.955,0.957,0.937)
c.fill(CGRect(x:0,y:0,width:1024,height:512))
for k in 0..<3 {
 if k==0{tint(0.98,0.42,0.12)}else{tint(0.02,0.234,0.32)}
 let x=CGFloat(48+60*k)
 c.beginPath()
 c.move(to:CGPoint(x:x,y:226))
 for p in [(45,0),(93,75),(45,150),(0,150),(48,75)]{c.addLine(to:CGPoint(x:x+CGFloat(p.0),y:226+CGFloat(p.1)))}
 c.closePath();c.fillPath()
}
legend("한결배송","AppleSDGothicNeo-Heavy",622,148,602,299)
legend("H A N G Y E O L    E X P R E S S","Arial-BoldMT",660,39,590,157)
tint(0.02,0.234,0.32)
c.fill(CGRect(x:0,y:0,width:1024,height:52))
tint(0.98,0.42,0.12)
c.fill(CGRect(x:0,y:52,width:1024,height:20))
let dst=CGImageDestinationCreateWithURL(URL(fileURLWithPath:CommandLine.arguments[1]) as CFURL,"public.png" as CFString,1,nil)!
CGImageDestinationAddImage(dst,c.makeImage()!,nil)
precondition(CGImageDestinationFinalize(dst))

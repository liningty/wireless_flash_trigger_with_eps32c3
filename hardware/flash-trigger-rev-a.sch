<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE eagle SYSTEM "eagle.dtd">
<eagle version="9.6.2">
  <drawing>
    <settings>
      <setting alwaysvectorfont="no" />
    </settings>
    <grid distance="0.1" unitdist="inch" unit="inch" style="lines" multiple="1" display="yes" altdistance="0.01" altunitdist="inch" altunit="inch" />
    <layers>
      <layer number="91" name="Nets" color="2" fill="1" visible="yes" active="yes" />
      <layer number="92" name="Busses" color="1" fill="1" visible="yes" active="yes" />
      <layer number="93" name="Pins" color="2" fill="1" visible="yes" active="yes" />
      <layer number="94" name="Symbols" color="4" fill="1" visible="yes" active="yes" />
      <layer number="95" name="Names" color="7" fill="1" visible="yes" active="yes" />
      <layer number="96" name="Values" color="7" fill="1" visible="yes" active="yes" />
      <layer number="97" name="Info" color="7" fill="1" visible="yes" active="yes" />
      <layer number="98" name="Guide" color="6" fill="1" visible="yes" active="yes" />
    </layers>
    <schematic>
      <libraries>
        <library name="trigger-reva">
          <symbols>
            <symbol name="J1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-16.51" width="0.254" layer="94" />
              <wire x1="7.62" y1="-16.51" x2="-7.62" y2="-16.51" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-16.51" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="VBUS" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="CC1" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="CC2" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="D+" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="D-" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-12.7" visible="pin" length="middle" direction="pas" />
              <pin name="SHIELD" x="-12.7" y="-15.24" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="D1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-13.97" width="0.254" layer="94" />
              <wire x1="7.62" y1="-13.97" x2="-7.62" y2="-13.97" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-13.97" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="IO1A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="IO2A" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="IO2B" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="VBUS" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
              <pin name="IO1B" x="-12.7" y="-12.7" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="F1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="IN" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="OUT" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="U1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-13.97" width="0.254" layer="94" />
              <wire x1="7.62" y1="-13.97" x2="-7.62" y2="-13.97" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-13.97" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="FB" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="EN" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="VIN" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="SW" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
              <pin name="BST" x="-12.7" y="-12.7" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="L1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C2">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C3">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="U2">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-44.45" width="0.254" layer="94" />
              <wire x1="7.62" y1="-44.45" x2="-7.62" y2="-44.45" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-44.45" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="3V3" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="EN" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="IO0" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="IO1" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="IO2" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
              <pin name="IO3" x="-12.7" y="-12.7" visible="pin" length="middle" direction="pas" />
              <pin name="IO4" x="-12.7" y="-15.24" visible="pin" length="middle" direction="pas" />
              <pin name="IO5" x="-12.7" y="-17.78" visible="pin" length="middle" direction="pas" />
              <pin name="IO6" x="-12.7" y="-20.32" visible="pin" length="middle" direction="pas" />
              <pin name="IO7" x="-12.7" y="-22.86" visible="pin" length="middle" direction="pas" />
              <pin name="IO8" x="-12.7" y="-25.4" visible="pin" length="middle" direction="pas" />
              <pin name="IO9" x="-12.7" y="-27.94" visible="pin" length="middle" direction="pas" />
              <pin name="IO10" x="-12.7" y="-30.48" visible="pin" length="middle" direction="pas" />
              <pin name="IO18" x="-12.7" y="-33.02" visible="pin" length="middle" direction="pas" />
              <pin name="IO19" x="-12.7" y="-35.56" visible="pin" length="middle" direction="pas" />
              <pin name="RXD0" x="-12.7" y="-38.1" visible="pin" length="middle" direction="pas" />
              <pin name="TXD0" x="-12.7" y="-40.64" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-43.18" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="J2">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-19.05" width="0.254" layer="94" />
              <wire x1="7.62" y1="-19.05" x2="-7.62" y2="-19.05" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-19.05" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="VDD" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="SCK" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="SDA" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="CS" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
              <pin name="DC" x="-12.7" y="-12.7" visible="pin" length="middle" direction="pas" />
              <pin name="RST_N" x="-12.7" y="-15.24" visible="pin" length="middle" direction="pas" />
              <pin name="BL_EN_N" x="-12.7" y="-17.78" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="J3">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-11.43" width="0.254" layer="94" />
              <wire x1="7.62" y1="-11.43" x2="-7.62" y2="-11.43" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-11.43" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="VDD" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="SDA" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
              <pin name="SCL" x="-12.7" y="-7.62" visible="pin" length="middle" direction="pas" />
              <pin name="RST_N" x="-12.7" y="-10.16" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R2">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C4">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R3">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C5">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="SW1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="SW2">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="J4">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-6.35" width="0.254" layer="94" />
              <wire x1="7.62" y1="-6.35" x2="-7.62" y2="-6.35" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-6.35" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="RX" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="TX" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="GND" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R4">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R5">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R6">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R7">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R8">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="Q1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-6.35" width="0.254" layer="94" />
              <wire x1="7.62" y1="-6.35" x2="-7.62" y2="-6.35" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-6.35" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="G" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="S" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
              <pin name="D" x="-12.7" y="-5.08" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="BZ1">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="P" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="N" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R9">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R10">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C6">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="C7">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R11">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R12">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="R13">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
            <symbol name="SW3">
              <wire x1="-7.62" y1="1.27" x2="7.62" y2="1.27" width="0.254" layer="94" />
              <wire x1="7.62" y1="1.27" x2="7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="7.62" y1="-3.81" x2="-7.62" y2="-3.81" width="0.254" layer="94" />
              <wire x1="-7.62" y1="-3.81" x2="-7.62" y2="1.27" width="0.254" layer="94" />
              <text x="-7.62" y="2.032" size="1.42" layer="95">&gt;NAME</text>
              <text x="-1.27" y="2.032" size="1.42" layer="96">&gt;VALUE</text>
              <pin name="A" x="-12.7" y="0" visible="pin" length="middle" direction="pas" />
              <pin name="B" x="-12.7" y="-2.54" visible="pin" length="middle" direction="pas" />
            </symbol>
          </symbols>
          <devicesets>
            <deviceset name="J1" prefix="J" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="J1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="D1" prefix="D" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="D1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="F1" prefix="F" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="F1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R1" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="U1" prefix="U" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="U1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="L1" prefix="L" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="L1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C1" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C2" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C2" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C3" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C3" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="U2" prefix="U" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="U2" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="J2" prefix="J" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="J2" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="J3" prefix="J" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="J3" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R2" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R2" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C4" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C4" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R3" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R3" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C5" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C5" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="SW1" prefix="SW" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="SW1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="SW2" prefix="SW" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="SW2" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="J4" prefix="J" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="J4" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R4" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R4" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R5" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R5" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R6" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R6" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R7" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R7" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R8" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R8" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="Q1" prefix="Q" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="Q1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="BZ1" prefix="BZ" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="BZ1" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R9" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R9" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R10" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R10" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C6" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C6" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="C7" prefix="C" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="C7" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R11" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R11" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R12" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R12" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="R13" prefix="R" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="R13" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
            <deviceset name="SW3" prefix="SW" uservalue="yes">
              <gates>
                <gate name="G$1" symbol="SW3" x="0" y="0" />
              </gates>
              <devices>
                <device name="">
                  <technologies>
                    <technology name="" />
                  </technologies>
                </device>
              </devices>
            </deviceset>
          </devicesets>
        </library>
      </libraries>
      <classes>
        <class number="0" name="default" width="0" drill="0" />
      </classes>
      <parts>
        <part name="J1" library="trigger-reva" deviceset="J1" device="" value="USB-C 2.0 UFP" />
        <part name="D1" library="trigger-reva" deviceset="D1" device="" value="USBLC6-2SC6" />
        <part name="F1" library="trigger-reva" deviceset="F1" device="" value="PTC 0.75 A" />
        <part name="R1" library="trigger-reva" deviceset="R1" device="" value="5.1k 1%" />
        <part name="U1" library="trigger-reva" deviceset="U1" device="" value="AP63203WU-7" />
        <part name="L1" library="trigger-reva" deviceset="L1" device="" value="4.7 uH &gt;= 2.5 A" />
        <part name="C1" library="trigger-reva" deviceset="C1" device="" value="10 uF X7R" />
        <part name="C2" library="trigger-reva" deviceset="C2" device="" value="100 nF X7R" />
        <part name="C3" library="trigger-reva" deviceset="C3" device="" value="22 uF X7R" />
        <part name="U2" library="trigger-reva" deviceset="U2" device="" value="ESP32-C3-MINI-1-H8X" />
        <part name="J2" library="trigger-reva" deviceset="J2" device="" value="ST7789 daughterboard" />
        <part name="J3" library="trigger-reva" deviceset="J3" device="" value="FT6336 daughterboard" />
        <part name="R2" library="trigger-reva" deviceset="R2" device="" value="5.1k 1%" />
        <part name="C4" library="trigger-reva" deviceset="C4" device="" value="22 uF X7R" />
        <part name="R3" library="trigger-reva" deviceset="R3" device="" value="10k EN pull-up" />
        <part name="C5" library="trigger-reva" deviceset="C5" device="" value="1 uF EN" />
        <part name="SW1" library="trigger-reva" deviceset="SW1" device="" value="RESET NO" />
        <part name="SW2" library="trigger-reva" deviceset="SW2" device="" value="BOOT NO" />
        <part name="J4" library="trigger-reva" deviceset="J4" device="" value="UART0 test pads" />
        <part name="R4" library="trigger-reva" deviceset="R4" device="" value="10k BOOT" />
        <part name="R5" library="trigger-reva" deviceset="R5" device="" value="10k GPIO8" />
        <part name="R6" library="trigger-reva" deviceset="R6" device="" value="10k GPIO2" />
        <part name="R7" library="trigger-reva" deviceset="R7" device="" value="4.7k SDA" />
        <part name="R8" library="trigger-reva" deviceset="R8" device="" value="4.7k SCL" />
        <part name="Q1" library="trigger-reva" deviceset="Q1" device="" value="AO3400A" />
        <part name="BZ1" library="trigger-reva" deviceset="BZ1" device="" value="3.3 V active piezo" />
        <part name="R9" library="trigger-reva" deviceset="R9" device="" value="100R gate" />
        <part name="R10" library="trigger-reva" deviceset="R10" device="" value="100k gate" />
        <part name="C6" library="trigger-reva" deviceset="C6" device="" value="10 uF near U2" />
        <part name="C7" library="trigger-reva" deviceset="C7" device="" value="100 nF near U2" />
        <part name="R11" library="trigger-reva" deviceset="R11" device="" value="22R USB D+" />
        <part name="R12" library="trigger-reva" deviceset="R12" device="" value="22R USB D-" />
        <part name="R13" library="trigger-reva" deviceset="R13" device="" value="10k SHUTTER" />
        <part name="SW3" library="trigger-reva" deviceset="SW3" device="" value="SHUTTER NO" />
      </parts>
      <sheets>
        <sheet>
          <plain>
            <text x="7.62" y="160.02" size="2.25" layer="97">USB-C · POWER INPUT</text>
            <text x="99.06" y="160.02" size="2.25" layer="97">3.3 V BUCK</text>
            <text x="182.88" y="160.02" size="2.25" layer="97">ESP32-C3 MODULE</text>
            <text x="261.62" y="160.02" size="2.25" layer="97">LCD / TOUCH</text>
            <text x="7.62" y="68.58" size="2.25" layer="97">BOOT · RESET · UART</text>
            <text x="99.06" y="68.58" size="2.25" layer="97">STRAPS / I2C</text>
            <text x="182.88" y="68.58" size="2.25" layer="97">SOUND / SHUTTER</text>
            <text x="261.62" y="68.58" size="2.25" layer="97">MODULE DECOUPLING</text>
          </plain>
          <instances>
            <instance part="J1" gate="G$1" x="50.8" y="142.24" />
            <instance part="D1" gate="G$1" x="50.8" y="114.3" />
            <instance part="F1" gate="G$1" x="50.8" y="88.9" />
            <instance part="R1" gate="G$1" x="50.8" y="76.2" />
            <instance part="U1" gate="G$1" x="132.08" y="139.7" />
            <instance part="L1" gate="G$1" x="132.08" y="114.3" />
            <instance part="C1" gate="G$1" x="132.08" y="101.6" />
            <instance part="C2" gate="G$1" x="132.08" y="88.9" />
            <instance part="C3" gate="G$1" x="132.08" y="76.2" />
            <instance part="U2" gate="G$1" x="220.98" y="139.7" />
            <instance part="J2" gate="G$1" x="297.18" y="139.7" />
            <instance part="J3" gate="G$1" x="297.18" y="111.76" />
            <instance part="R2" gate="G$1" x="297.18" y="88.9" />
            <instance part="C4" gate="G$1" x="297.18" y="76.2" />
            <instance part="R3" gate="G$1" x="50.8" y="50.8" />
            <instance part="C5" gate="G$1" x="50.8" y="38.1" />
            <instance part="SW1" gate="G$1" x="50.8" y="25.4" />
            <instance part="SW2" gate="G$1" x="50.8" y="12.7" />
            <instance part="J4" gate="G$1" x="88.9" y="10.16" />
            <instance part="R4" gate="G$1" x="132.08" y="50.8" />
            <instance part="R5" gate="G$1" x="132.08" y="38.1" />
            <instance part="R6" gate="G$1" x="132.08" y="25.4" />
            <instance part="R7" gate="G$1" x="132.08" y="12.7" />
            <instance part="R8" gate="G$1" x="172.72" y="12.7" />
            <instance part="Q1" gate="G$1" x="220.98" y="50.8" />
            <instance part="BZ1" gate="G$1" x="220.98" y="38.1" />
            <instance part="R9" gate="G$1" x="220.98" y="25.4" />
            <instance part="R10" gate="G$1" x="220.98" y="12.7" />
            <instance part="C6" gate="G$1" x="297.18" y="55.88" />
            <instance part="C7" gate="G$1" x="297.18" y="43.18" />
            <instance part="R11" gate="G$1" x="297.18" y="30.48" />
            <instance part="R12" gate="G$1" x="297.18" y="17.78" />
            <instance part="R13" gate="G$1" x="261.62" y="12.7" />
            <instance part="SW3" gate="G$1" x="261.62" y="25.4" />
          </instances>
          <busses />
          <nets>
            <net name="3V3" class="0">
              <segment>
                <pinref part="U1" gate="G$1" pin="FB" />
                <wire x1="119.38" y1="139.7" x2="109.22" y2="139.7" width="0.1524" layer="91" />
                <label x="109.22" y="139.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="L1" gate="G$1" pin="B" />
                <wire x1="119.38" y1="111.76" x2="109.22" y2="111.76" width="0.1524" layer="91" />
                <label x="109.22" y="111.76" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C3" gate="G$1" pin="A" />
                <wire x1="119.38" y1="76.2" x2="109.22" y2="76.2" width="0.1524" layer="91" />
                <label x="109.22" y="76.2" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="U2" gate="G$1" pin="3V3" />
                <wire x1="208.28" y1="139.7" x2="198.12" y2="139.7" width="0.1524" layer="91" />
                <label x="198.12" y="139.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="VDD" />
                <wire x1="284.48" y1="139.7" x2="274.32" y2="139.7" width="0.1524" layer="91" />
                <label x="274.32" y="139.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J3" gate="G$1" pin="VDD" />
                <wire x1="284.48" y1="111.76" x2="274.32" y2="111.76" width="0.1524" layer="91" />
                <label x="274.32" y="111.76" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C4" gate="G$1" pin="A" />
                <wire x1="284.48" y1="76.2" x2="274.32" y2="76.2" width="0.1524" layer="91" />
                <label x="274.32" y="76.2" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R3" gate="G$1" pin="A" />
                <wire x1="38.1" y1="50.8" x2="27.94" y2="50.8" width="0.1524" layer="91" />
                <label x="27.94" y="50.8" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R4" gate="G$1" pin="A" />
                <wire x1="119.38" y1="50.8" x2="109.22" y2="50.8" width="0.1524" layer="91" />
                <label x="109.22" y="50.8" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R5" gate="G$1" pin="A" />
                <wire x1="119.38" y1="38.1" x2="109.22" y2="38.1" width="0.1524" layer="91" />
                <label x="109.22" y="38.1" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R6" gate="G$1" pin="A" />
                <wire x1="119.38" y1="25.4" x2="109.22" y2="25.4" width="0.1524" layer="91" />
                <label x="109.22" y="25.4" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R7" gate="G$1" pin="A" />
                <wire x1="119.38" y1="12.7" x2="109.22" y2="12.7" width="0.1524" layer="91" />
                <label x="109.22" y="12.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R8" gate="G$1" pin="A" />
                <wire x1="160.02" y1="12.7" x2="149.86" y2="12.7" width="0.1524" layer="91" />
                <label x="149.86" y="12.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="BZ1" gate="G$1" pin="P" />
                <wire x1="208.28" y1="38.1" x2="198.12" y2="38.1" width="0.1524" layer="91" />
                <label x="198.12" y="38.1" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C6" gate="G$1" pin="A" />
                <wire x1="284.48" y1="55.88" x2="274.32" y2="55.88" width="0.1524" layer="91" />
                <label x="274.32" y="55.88" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C7" gate="G$1" pin="A" />
                <wire x1="284.48" y1="43.18" x2="274.32" y2="43.18" width="0.1524" layer="91" />
                <label x="274.32" y="43.18" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R13" gate="G$1" pin="A" />
                <wire x1="248.92" y1="12.7" x2="238.76" y2="12.7" width="0.1524" layer="91" />
                <label x="238.76" y="12.7" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BEEP_EN" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO10" />
                <wire x1="208.28" y1="109.22" x2="198.12" y2="109.22" width="0.1524" layer="91" />
                <label x="198.12" y="109.22" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R9" gate="G$1" pin="A" />
                <wire x1="208.28" y1="25.4" x2="198.12" y2="25.4" width="0.1524" layer="91" />
                <label x="198.12" y="25.4" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BEEP_GATE" class="0">
              <segment>
                <pinref part="Q1" gate="G$1" pin="G" />
                <wire x1="208.28" y1="50.8" x2="198.12" y2="50.8" width="0.1524" layer="91" />
                <label x="198.12" y="50.8" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R9" gate="G$1" pin="B" />
                <wire x1="208.28" y1="22.86" x2="198.12" y2="22.86" width="0.1524" layer="91" />
                <label x="198.12" y="22.86" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R10" gate="G$1" pin="A" />
                <wire x1="208.28" y1="12.7" x2="198.12" y2="12.7" width="0.1524" layer="91" />
                <label x="198.12" y="12.7" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BL_EN_N" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO2" />
                <wire x1="208.28" y1="129.54" x2="198.12" y2="129.54" width="0.1524" layer="91" />
                <label x="198.12" y="129.54" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="BL_EN_N" />
                <wire x1="284.48" y1="121.92" x2="274.32" y2="121.92" width="0.1524" layer="91" />
                <label x="274.32" y="121.92" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R6" gate="G$1" pin="B" />
                <wire x1="119.38" y1="22.86" x2="109.22" y2="22.86" width="0.1524" layer="91" />
                <label x="109.22" y="22.86" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BOOT_N" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO9" />
                <wire x1="208.28" y1="111.76" x2="198.12" y2="111.76" width="0.1524" layer="91" />
                <label x="198.12" y="111.76" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW2" gate="G$1" pin="A" />
                <wire x1="38.1" y1="12.7" x2="27.94" y2="12.7" width="0.1524" layer="91" />
                <label x="27.94" y="12.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R4" gate="G$1" pin="B" />
                <wire x1="119.38" y1="48.26" x2="109.22" y2="48.26" width="0.1524" layer="91" />
                <label x="109.22" y="48.26" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BUCK_BST" class="0">
              <segment>
                <pinref part="U1" gate="G$1" pin="BST" />
                <wire x1="119.38" y1="127" x2="109.22" y2="127" width="0.1524" layer="91" />
                <label x="109.22" y="127" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C2" gate="G$1" pin="A" />
                <wire x1="119.38" y1="88.9" x2="109.22" y2="88.9" width="0.1524" layer="91" />
                <label x="109.22" y="88.9" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BUCK_SW" class="0">
              <segment>
                <pinref part="U1" gate="G$1" pin="SW" />
                <wire x1="119.38" y1="129.54" x2="109.22" y2="129.54" width="0.1524" layer="91" />
                <label x="109.22" y="129.54" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="L1" gate="G$1" pin="A" />
                <wire x1="119.38" y1="114.3" x2="109.22" y2="114.3" width="0.1524" layer="91" />
                <label x="109.22" y="114.3" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C2" gate="G$1" pin="B" />
                <wire x1="119.38" y1="86.36" x2="109.22" y2="86.36" width="0.1524" layer="91" />
                <label x="109.22" y="86.36" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="BUZZ_LOW" class="0">
              <segment>
                <pinref part="Q1" gate="G$1" pin="D" />
                <wire x1="208.28" y1="45.72" x2="198.12" y2="45.72" width="0.1524" layer="91" />
                <label x="198.12" y="45.72" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="BZ1" gate="G$1" pin="N" />
                <wire x1="208.28" y1="35.56" x2="198.12" y2="35.56" width="0.1524" layer="91" />
                <label x="198.12" y="35.56" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="CC1" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="CC1" />
                <wire x1="38.1" y1="139.7" x2="27.94" y2="139.7" width="0.1524" layer="91" />
                <label x="27.94" y="139.7" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R1" gate="G$1" pin="A" />
                <wire x1="38.1" y1="76.2" x2="27.94" y2="76.2" width="0.1524" layer="91" />
                <label x="27.94" y="76.2" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="CC2" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="CC2" />
                <wire x1="38.1" y1="137.16" x2="27.94" y2="137.16" width="0.1524" layer="91" />
                <label x="27.94" y="137.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R2" gate="G$1" pin="A" />
                <wire x1="284.48" y1="88.9" x2="274.32" y2="88.9" width="0.1524" layer="91" />
                <label x="274.32" y="88.9" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="GND" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="GND" />
                <wire x1="38.1" y1="129.54" x2="27.94" y2="129.54" width="0.1524" layer="91" />
                <label x="27.94" y="129.54" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J1" gate="G$1" pin="SHIELD" />
                <wire x1="38.1" y1="127" x2="27.94" y2="127" width="0.1524" layer="91" />
                <label x="27.94" y="127" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="GND" />
                <wire x1="38.1" y1="111.76" x2="27.94" y2="111.76" width="0.1524" layer="91" />
                <label x="27.94" y="111.76" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R1" gate="G$1" pin="B" />
                <wire x1="38.1" y1="73.66" x2="27.94" y2="73.66" width="0.1524" layer="91" />
                <label x="27.94" y="73.66" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="U1" gate="G$1" pin="GND" />
                <wire x1="119.38" y1="132.08" x2="109.22" y2="132.08" width="0.1524" layer="91" />
                <label x="109.22" y="132.08" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C1" gate="G$1" pin="B" />
                <wire x1="119.38" y1="99.06" x2="109.22" y2="99.06" width="0.1524" layer="91" />
                <label x="109.22" y="99.06" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C3" gate="G$1" pin="B" />
                <wire x1="119.38" y1="73.66" x2="109.22" y2="73.66" width="0.1524" layer="91" />
                <label x="109.22" y="73.66" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="U2" gate="G$1" pin="GND" />
                <wire x1="208.28" y1="96.52" x2="198.12" y2="96.52" width="0.1524" layer="91" />
                <label x="198.12" y="96.52" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="GND" />
                <wire x1="284.48" y1="137.16" x2="274.32" y2="137.16" width="0.1524" layer="91" />
                <label x="274.32" y="137.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J3" gate="G$1" pin="GND" />
                <wire x1="284.48" y1="109.22" x2="274.32" y2="109.22" width="0.1524" layer="91" />
                <label x="274.32" y="109.22" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R2" gate="G$1" pin="B" />
                <wire x1="284.48" y1="86.36" x2="274.32" y2="86.36" width="0.1524" layer="91" />
                <label x="274.32" y="86.36" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C4" gate="G$1" pin="B" />
                <wire x1="284.48" y1="73.66" x2="274.32" y2="73.66" width="0.1524" layer="91" />
                <label x="274.32" y="73.66" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C5" gate="G$1" pin="B" />
                <wire x1="38.1" y1="35.56" x2="27.94" y2="35.56" width="0.1524" layer="91" />
                <label x="27.94" y="35.56" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW1" gate="G$1" pin="B" />
                <wire x1="38.1" y1="22.86" x2="27.94" y2="22.86" width="0.1524" layer="91" />
                <label x="27.94" y="22.86" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW2" gate="G$1" pin="B" />
                <wire x1="38.1" y1="10.16" x2="27.94" y2="10.16" width="0.1524" layer="91" />
                <label x="27.94" y="10.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J4" gate="G$1" pin="GND" />
                <wire x1="76.2" y1="5.08" x2="66.04" y2="5.08" width="0.1524" layer="91" />
                <label x="66.04" y="5.08" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="Q1" gate="G$1" pin="S" />
                <wire x1="208.28" y1="48.26" x2="198.12" y2="48.26" width="0.1524" layer="91" />
                <label x="198.12" y="48.26" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R10" gate="G$1" pin="B" />
                <wire x1="208.28" y1="10.16" x2="198.12" y2="10.16" width="0.1524" layer="91" />
                <label x="198.12" y="10.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C6" gate="G$1" pin="B" />
                <wire x1="284.48" y1="53.34" x2="274.32" y2="53.34" width="0.1524" layer="91" />
                <label x="274.32" y="53.34" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C7" gate="G$1" pin="B" />
                <wire x1="284.48" y1="40.64" x2="274.32" y2="40.64" width="0.1524" layer="91" />
                <label x="274.32" y="40.64" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW3" gate="G$1" pin="B" />
                <wire x1="248.92" y1="22.86" x2="238.76" y2="22.86" width="0.1524" layer="91" />
                <label x="238.76" y="22.86" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="LCD_CS" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO4" />
                <wire x1="208.28" y1="124.46" x2="198.12" y2="124.46" width="0.1524" layer="91" />
                <label x="198.12" y="124.46" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="CS" />
                <wire x1="284.48" y1="129.54" x2="274.32" y2="129.54" width="0.1524" layer="91" />
                <label x="274.32" y="129.54" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="LCD_DC" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO6" />
                <wire x1="208.28" y1="119.38" x2="198.12" y2="119.38" width="0.1524" layer="91" />
                <label x="198.12" y="119.38" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="DC" />
                <wire x1="284.48" y1="127" x2="274.32" y2="127" width="0.1524" layer="91" />
                <label x="274.32" y="127" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="LCD_MOSI" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO5" />
                <wire x1="208.28" y1="121.92" x2="198.12" y2="121.92" width="0.1524" layer="91" />
                <label x="198.12" y="121.92" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="SDA" />
                <wire x1="284.48" y1="132.08" x2="274.32" y2="132.08" width="0.1524" layer="91" />
                <label x="274.32" y="132.08" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="LCD_SCK" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO3" />
                <wire x1="208.28" y1="127" x2="198.12" y2="127" width="0.1524" layer="91" />
                <label x="198.12" y="127" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="SCK" />
                <wire x1="284.48" y1="134.62" x2="274.32" y2="134.62" width="0.1524" layer="91" />
                <label x="274.32" y="134.62" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="SHUTTER_N" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO7" />
                <wire x1="208.28" y1="116.84" x2="198.12" y2="116.84" width="0.1524" layer="91" />
                <label x="198.12" y="116.84" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R13" gate="G$1" pin="B" />
                <wire x1="248.92" y1="10.16" x2="238.76" y2="10.16" width="0.1524" layer="91" />
                <label x="238.76" y="10.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW3" gate="G$1" pin="A" />
                <wire x1="248.92" y1="25.4" x2="238.76" y2="25.4" width="0.1524" layer="91" />
                <label x="238.76" y="25.4" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="STRAP8" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO8" />
                <wire x1="208.28" y1="114.3" x2="198.12" y2="114.3" width="0.1524" layer="91" />
                <label x="198.12" y="114.3" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R5" gate="G$1" pin="B" />
                <wire x1="119.38" y1="35.56" x2="109.22" y2="35.56" width="0.1524" layer="91" />
                <label x="109.22" y="35.56" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="SYS_EN" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="EN" />
                <wire x1="208.28" y1="137.16" x2="198.12" y2="137.16" width="0.1524" layer="91" />
                <label x="198.12" y="137.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J2" gate="G$1" pin="RST_N" />
                <wire x1="284.48" y1="124.46" x2="274.32" y2="124.46" width="0.1524" layer="91" />
                <label x="274.32" y="124.46" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J3" gate="G$1" pin="RST_N" />
                <wire x1="284.48" y1="101.6" x2="274.32" y2="101.6" width="0.1524" layer="91" />
                <label x="274.32" y="101.6" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R3" gate="G$1" pin="B" />
                <wire x1="38.1" y1="48.26" x2="27.94" y2="48.26" width="0.1524" layer="91" />
                <label x="27.94" y="48.26" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C5" gate="G$1" pin="A" />
                <wire x1="38.1" y1="38.1" x2="27.94" y2="38.1" width="0.1524" layer="91" />
                <label x="27.94" y="38.1" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="SW1" gate="G$1" pin="A" />
                <wire x1="38.1" y1="25.4" x2="27.94" y2="25.4" width="0.1524" layer="91" />
                <label x="27.94" y="25.4" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="TOUCH_SCL" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO1" />
                <wire x1="208.28" y1="132.08" x2="198.12" y2="132.08" width="0.1524" layer="91" />
                <label x="198.12" y="132.08" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J3" gate="G$1" pin="SCL" />
                <wire x1="284.48" y1="104.14" x2="274.32" y2="104.14" width="0.1524" layer="91" />
                <label x="274.32" y="104.14" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R8" gate="G$1" pin="B" />
                <wire x1="160.02" y1="10.16" x2="149.86" y2="10.16" width="0.1524" layer="91" />
                <label x="149.86" y="10.16" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="TOUCH_SDA" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO0" />
                <wire x1="208.28" y1="134.62" x2="198.12" y2="134.62" width="0.1524" layer="91" />
                <label x="198.12" y="134.62" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J3" gate="G$1" pin="SDA" />
                <wire x1="284.48" y1="106.68" x2="274.32" y2="106.68" width="0.1524" layer="91" />
                <label x="274.32" y="106.68" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R7" gate="G$1" pin="B" />
                <wire x1="119.38" y1="10.16" x2="109.22" y2="10.16" width="0.1524" layer="91" />
                <label x="109.22" y="10.16" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="UART_RX" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="RXD0" />
                <wire x1="208.28" y1="101.6" x2="198.12" y2="101.6" width="0.1524" layer="91" />
                <label x="198.12" y="101.6" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J4" gate="G$1" pin="RX" />
                <wire x1="76.2" y1="10.16" x2="66.04" y2="10.16" width="0.1524" layer="91" />
                <label x="66.04" y="10.16" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="UART_TX" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="TXD0" />
                <wire x1="208.28" y1="99.06" x2="198.12" y2="99.06" width="0.1524" layer="91" />
                <label x="198.12" y="99.06" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="J4" gate="G$1" pin="TX" />
                <wire x1="76.2" y1="7.62" x2="66.04" y2="7.62" width="0.1524" layer="91" />
                <label x="66.04" y="7.62" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="USB_N_CONN" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="D-" />
                <wire x1="38.1" y1="132.08" x2="27.94" y2="132.08" width="0.1524" layer="91" />
                <label x="27.94" y="132.08" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="IO2A" />
                <wire x1="38.1" y1="109.22" x2="27.94" y2="109.22" width="0.1524" layer="91" />
                <label x="27.94" y="109.22" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="IO2B" />
                <wire x1="38.1" y1="106.68" x2="27.94" y2="106.68" width="0.1524" layer="91" />
                <label x="27.94" y="106.68" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R12" gate="G$1" pin="A" />
                <wire x1="284.48" y1="17.78" x2="274.32" y2="17.78" width="0.1524" layer="91" />
                <label x="274.32" y="17.78" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="USB_N_MCU" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO18" />
                <wire x1="208.28" y1="106.68" x2="198.12" y2="106.68" width="0.1524" layer="91" />
                <label x="198.12" y="106.68" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R12" gate="G$1" pin="B" />
                <wire x1="284.48" y1="15.24" x2="274.32" y2="15.24" width="0.1524" layer="91" />
                <label x="274.32" y="15.24" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="USB_P_CONN" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="D+" />
                <wire x1="38.1" y1="134.62" x2="27.94" y2="134.62" width="0.1524" layer="91" />
                <label x="27.94" y="134.62" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="IO1A" />
                <wire x1="38.1" y1="114.3" x2="27.94" y2="114.3" width="0.1524" layer="91" />
                <label x="27.94" y="114.3" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="IO1B" />
                <wire x1="38.1" y1="101.6" x2="27.94" y2="101.6" width="0.1524" layer="91" />
                <label x="27.94" y="101.6" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R11" gate="G$1" pin="A" />
                <wire x1="284.48" y1="30.48" x2="274.32" y2="30.48" width="0.1524" layer="91" />
                <label x="274.32" y="30.48" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="USB_P_MCU" class="0">
              <segment>
                <pinref part="U2" gate="G$1" pin="IO19" />
                <wire x1="208.28" y1="104.14" x2="198.12" y2="104.14" width="0.1524" layer="91" />
                <label x="198.12" y="104.14" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="R11" gate="G$1" pin="B" />
                <wire x1="284.48" y1="27.94" x2="274.32" y2="27.94" width="0.1524" layer="91" />
                <label x="274.32" y="27.94" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="VBUS" class="0">
              <segment>
                <pinref part="J1" gate="G$1" pin="VBUS" />
                <wire x1="38.1" y1="142.24" x2="27.94" y2="142.24" width="0.1524" layer="91" />
                <label x="27.94" y="142.24" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="D1" gate="G$1" pin="VBUS" />
                <wire x1="38.1" y1="104.14" x2="27.94" y2="104.14" width="0.1524" layer="91" />
                <label x="27.94" y="104.14" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="F1" gate="G$1" pin="IN" />
                <wire x1="38.1" y1="88.9" x2="27.94" y2="88.9" width="0.1524" layer="91" />
                <label x="27.94" y="88.9" size="1.37" layer="95" />
              </segment>
            </net>
            <net name="VBUS_F" class="0">
              <segment>
                <pinref part="F1" gate="G$1" pin="OUT" />
                <wire x1="38.1" y1="86.36" x2="27.94" y2="86.36" width="0.1524" layer="91" />
                <label x="27.94" y="86.36" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="U1" gate="G$1" pin="EN" />
                <wire x1="119.38" y1="137.16" x2="109.22" y2="137.16" width="0.1524" layer="91" />
                <label x="109.22" y="137.16" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="U1" gate="G$1" pin="VIN" />
                <wire x1="119.38" y1="134.62" x2="109.22" y2="134.62" width="0.1524" layer="91" />
                <label x="109.22" y="134.62" size="1.37" layer="95" />
              </segment>
              <segment>
                <pinref part="C1" gate="G$1" pin="A" />
                <wire x1="119.38" y1="101.6" x2="109.22" y2="101.6" width="0.1524" layer="91" />
                <label x="109.22" y="101.6" size="1.37" layer="95" />
              </segment>
            </net>
          </nets>
        </sheet>
      </sheets>
    </schematic>
  </drawing>
</eagle>

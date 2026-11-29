from pcbkit.schematic import Cell, Q, Schematic, font, uid


class DeskMeterSchematic(Schematic):
    """Lay out the four module nets as uninterrupted horizontal connections."""

    def _cells(self, block, kinds, every):
        cells = super()._cells(block, kinds, every)
        # Include the standard rail symbol in the embedded symbol library.
        symbols = Cell(0)
        symbols.items.append(("power", self.symbol("power:+3V3"), "+3V3", 0, 0))
        return cells + [symbols]

    def _draw(self, blocks, paper_width, shape=2.0):
        items = []
        power_count = [0]
        nano, oled = self.parts
        center_y = 83.82
        nano_x, oled_x = 96.52, 198.12
        tap_x = 148.59

        self._instance(nano, 1, nano_x, center_y, 0,
                       (nano_x, 67.31), (nano_x, 71.12), None, items)
        self._instance(oled, 1, oled_x, center_y, 0,
                       (oled_x, 67.31), (oled_x, 71.12), None, items)

        def emit(*args):
            self._item(args, 0, 0, items, power_count)

        nano_pins = dict((nano["nets"][pin.number], pin) for pin in nano["symbol"].of(1)[0])
        oled_pins = dict((oled["nets"][pin.number], pin) for pin in oled["symbol"].of(1)[0])
        for net, pin in nano_pins.items():
            other = oled_pins[net]
            y = round(center_y - pin.y, 4)
            assert pin.y == other.y
            emit("wire", round(nano_x + pin.x, 4), y, tap_x, y)
            emit("wire", tap_x, y, round(oled_x + other.x, 4), y)
            if net in ("+3V3", "GND"):
                sign = -1 if net == "+3V3" else 1
                symbol_y = round(y + sign * 6.35, 4)
                emit("wire", tap_x, y, tap_x, symbol_y)
                emit("power", self.symbol("power:" + net), net, tap_x, symbol_y)
                items.append(["junction", ["at", tap_x, y], ["diameter", 0],
                              ["color", 0, 0, 0, 0], ["uuid", uid()]])
            else:
                label_y = round(y - 2.54, 4)
                emit("wire", tap_x, y, tap_x, label_y)
                emit("label", net, tap_x, label_y, "right")
                items.append(["junction", ["at", tap_x, y], ["diameter", 0],
                              ["color", 0, 0, 0, 0], ["uuid", uid()]])

        ground_y = round(center_y - nano_pins["GND"].y, 4)
        emit("power", self.symbol("power:PWR_FLAG"), "PWR_FLAG", tap_x, ground_y)

        for text, x, y in (
            ("PC USB powers U1 and carries serial data.", 76.2, 110.49),
            ("Use a 3.3 V I2C OLED module; match its printed pin names.", 76.2, 116.84),
            ("PWR_FLAG only marks the common ground for KiCad ERC.", 76.2, 123.19),
        ):
            items.append(["text", Q(text), ["exclude_from_sim", "no"], ["at", x, y, 0],
                          font(justify="left"), ["uuid", uid()]])
        return items, 249, 133


schematic = DeskMeterSchematic("board", title="GPT Desk Meter - Nano 33 BLE and I2C OLED", rev="1.0")
schematic.part("U1", "parts:Nano_33_BLE", "Arduino Nano 33 BLE", block="Modules",
               pins={"3V3": "+3V3", "A4": "I2C_SDA", "A5": "I2C_SCL", "GND": "GND"},
               fields={"Datasheet": "https://docs.arduino.cc/resources/pinouts/ABX00030-full-pinout.pdf"})
schematic.part("U2", "parts:OLED_I2C_4pin", "128x64 I2C OLED", block="Modules",
               pins={"VCC": "+3V3", "SDA": "I2C_SDA", "SCL": "I2C_SCL", "GND": "GND"})
schematic.flag("GND")

if __name__ == "__main__":
    schematic.write("board.kicad_sch")

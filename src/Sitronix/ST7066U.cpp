#include <cstdint>
#include <mmio/chips/Sitronix/ST7066U.hpp>

namespace MMIO::Chips::Sitronix::ST7066U
{
    ST7066U::ST7066U(uint8_t rows_, uint8_t cols_, ST7066UConfig& config_)
        : config(config_)
        , numRows(rows_)
        , numCols(cols_)
    {
        returnHome = Instructions::ReturnHome;
        entryMode = EntryModeSet::Base;
        dispCtrl = DisplayControl::Base;
        cursorCtrl = CursorControl::Base;
        busCtrl = FunctionSet::Base;
        CGRAMCtrl = SetCGRAM::Base;
        DDRAMCtrl = SetDDRAM::Base;

        CalcRAMOffsets(numRows, numCols);
    }

    void ST7066U::Initialize()
    {
        entryMode[EntryModeSet::CursorDirection] = config.cursorDir;
        entryMode[EntryModeSet::ShiftDisplay] = config.shiftDisplay;

        dispCtrl[DisplayControl::DisplayOn] = config.displayOn;
        // dispCtrl[DisplayControl::CursorBlink] = config.
        // dispCtrl[DisplayControl::CursorOn] = config.cursorSetting;

        cursorCtrl[CursorControl::Setting] = config.cursorSetting;

        busCtrl[FunctionSet::BusMode] = config.busMode;

        busCtrl[FunctionSet::FontMode] = config.fontMode;

        mode = config.busMode;

        // WRite
    }

    bool ST7066U::ClearDisplay()
    {
        return InstructionWrite(Instructions::ClearDisplay);
    }

    bool ST7066U::EnableCursor()
    {
        dispCtrl[DisplayControl::CursorOn] = 1;
        return InstructionWrite(dispCtrl.Value());
    }

    bool ST7066U::DisableCursor()
    {
        dispCtrl[DisplayControl::CursorOn] = 0;
        return InstructionWrite(dispCtrl.Value());
    }

    void ST7066U::Put(char c)
    {
        uint8_t lCol = col;
        uint8_t lRow = row;
        if (DataWrite(c)) {
            lCol++;
            if (lCol == numCols) {
                lCol = 0;
                lRow++;
                // ctrl.en = lRow > 2 ? 1 : 0;
                if (lRow == numRows) {
                    lRow = 0;
                }
            }

            col = lCol;
            row = lRow;
        }
    }


    void ST7066U::SetCursorStyle(CursorStyle style)
    {

    }

    void ST7066U::SetCursorBlink(bool shouldBlink)
    {

    }

    void ST7066U::SetCursorPos(uint8_t row, uint8_t col)
    {
        if (row >= MaxRows) {
            row = MaxRows - 1;
        }

        if (col >= MaxCols) {
            col = MaxCols - 1;
        }

        DDRAMCtrl[SetDDRAM::Address] = RAMOffsets[row] + col;

        if (InstructionWrite(DDRAMCtrl.Value())) {
            this->row = row;
            this->col = col;
        }
    }

    char ST7066U::Get(uint8_t row, uint8_t col)
    {
        DDRAMCtrl[SetDDRAM::Address] = RAMOffsets[row] + col;

        // set DDRAM address first, then set the RW pin to 1, and the controller
        // willwrite back the ASCII code for the character at the last specified
        // DDRAM address
        if (InstructionWrite(DDRAMCtrl.Value())) {
            uint8_t result;
            if (DataRead(result)) {
                return result;
            }
        }

        return '\0';

    }

    char ST7066U::Get()
    {
        return Get(row, col);
    }

    void ST7066U::CalcRAMOffsets(uint8_t rows, uint8_t cols)
    {
        // if we can fit onto one chip, do so, otherwise just use the default
        // offsets, more explained below

        if (rows * cols <= MaxCharsPerChip) {
            if (cols <= 20) {
                if (rows > 2) { // two lines per bank
                    RAMOffsets[0] = 0x00; // line 1 (bank 0)
                    RAMOffsets[1] = 0x40; // line 2 (bank 1)
                    RAMOffsets[2] = cols; // line 3 (bank 0)
                    RAMOffsets[3] = 0x40 + cols; // line 4 (bank 1)
                }
                // if one or two lines, then use default offsets
            }
        }
        else {
            NumChips = 2;
        }

        // if we have more than 20 columns per line, OR more than 80 total
        // characters we can can only have at most lines for a single chip
        // (i.e. 21x2 to 40x2). However, there does exist larger displays
        // such as 40x4. In these cases, the display is actually 2 chips
        // mulitplexed together. Lines 1 & 2 go to the first chip's bank 0
        // and 1, and lines 3 & 4 go the second chip's bank 0 & 1 so the
        // default offsets work here
    }

    bool ST7066U::BusTransfer(uint8_t& data)
    {
        if (mode == BusMode::_8Bit) {
            return Transfer(data, ctrl);
        }

        bool ok = true;

        // 4-bit: nibbles travel on D7..D4. I would use BitFields here, but
        // that actually makes the code _more_ confusing
        uint8_t high = data & 0xF0;
        uint8_t low = data << 4;
        BitField<uint8_t> dataView;

        ok &= Transfer(high, ctrl);
        dataView[Shared::HighNib] = high >> 4;

        ok &= Transfer(low, ctrl);
        dataView[Shared::LowNib] = low >> 4;

        data = dataView.Value();

        return ok;

    }


    bool ST7066U::InstructionRead(uint8_t& rb)
    {
        ctrl.rs = 0;
        ctrl.rw = 1;
        return BusTransfer(rb);
        // if (mode == BusMode::_8Bit) {
        //     return Transfer(rb, ctrl);
        // }
        // else if (mode == BusMode::_4Bit) {
        //     bool ok = true;

        //     uint8_t ret;
        //     BitField<uint8_t> result;

        //     // in 4 bit mode, the data is at pins d7..d4, so shift them down
        //     ok &= Transfer(ret, ctrl);
        //     result[Shared::HighNib] = ret >> 4;

        //     ok &= Transfer(ret, ctrl);
        //     result[Shared::LowNib] = ret >> 4;

        //     rb = result.Value();

        //     return ok;
        // }

        // return false;
    }

    bool ST7066U::InstructionWrite(uint8_t byte)
    {
        ctrl.rs = 0;
        ctrl.rw = 0;
        return BusTransfer(byte);

        // if (mode == BusMode::_8Bit) {
        //     return Transfer(byte, ctrl);
        // }
        // else if (mode == BusMode::_4Bit) {
        //     bool ok = true;

        //     uint8_t high = byte & 0xF0;
        //     uint8_t low = byte << 4;

        //     ok &= Transfer(high, ctrl);
        //     ok &= Transfer(low, ctrl);

        //     return ok;
        // }

        // return false;
    }

    bool ST7066U::DataRead(uint8_t& rb)
    {
        ctrl.rs = 1;
        ctrl.rw = 1;
        return BusTransfer(rb);

        // if (mode == BusMode::_8Bit) {
        //     return Transfer(rb, ctrl);
        // }
        // else if (mode == BusMode::_4Bit) {
        //     bool ok = true;

        //     uint8_t ret;
        //     BitField<uint8_t> result;

        //     // in 4 bit mode, the data is at pins d7..d4, so shift them down
        //     ok &= Transfer(ret, ctrl);
        //     result[Shared::HighNib] = ret >> 4;

        //     ok &= Transfer(ret, ctrl);
        //     result[Shared::LowNib] = ret >> 4;

        //     rb = result.Value();

        //     return ok;
        // }

        // return false;
    }

    bool ST7066U::DataWrite(uint8_t byte)
    {
        ctrl.rs = 1;
        ctrl.rw = 0;
        return BusTransfer(byte);

        // if (mode == BusMode::_8Bit) {
        //     return Transfer(byte, ctrl);
        // }
        // else if (mode == BusMode::_4Bit) {
        //     bool ok = true;

        //     uint8_t high = byte & 0xF0;
        //     uint8_t low = byte << 4;

        //     ok &= Transfer(high, ctrl);
        //     ok &= Transfer(low, ctrl);

        //     return ok;
        // }

        // return false;
    }
}
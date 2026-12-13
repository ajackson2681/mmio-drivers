#include <cstdint>
#include <mmio/chips/Sitronix/ST7066U.hpp>

namespace MMIO::Chips::Sitronix::ST7066U
{
    ST7066U::ST7066U(uint8_t rows_, uint8_t cols_, ST7066UConfig& config_)
        : config(config_)
        , clearDisplay(Instructions::ClearDisplay)
        , returnHome(Instructions::ReturnHome)
        , entryMode(Instructions::EntryModeSet)
        , dispCtrl(Instructions::DisplayControl)
        , cursorCtrl(Instructions::CursorControl)
        , busCtrl(Instructions::FunctionSet)
        , CGRAMCtrl(Instructions::SetCGRAM)
        , DDRAMCtrl(Instructions::SetDDRAM)
        , numRows(rows_)
        , numCols(cols_)
        , row(0)
        , col(0)
    {
        entryMode[EntryModeSet::CursorDirection] = config.cursorDir;
        entryMode[EntryModeSet::ShiftDisplay] = config.shiftDisplay;

        dispCtrl[DisplayControl::DisplayOn] = config.displayOn;
        // dispCtrl[DisplayControl::CursorBlink] = config
        // dispCtrl[DisplayControl::CursorOn] = config.cursorSetting;

        cursorCtrl[CursorControl::Setting] = config.cursorSetting;

        busCtrl[FunctionSet::FontMode] = config.fontMode;
        busCtrl[FunctionSet::BusMode] = config.busMode;

        CalcRAMOffsets(numRows, numCols);
    }

    void ST7066U::InitSequence()
    {
        Delay(45000); // > 40ms

        InstructionWrite(Instructions::InitialByte);

        // send the actual bus control parameters
        InstructionWrite(busCtrl.Value());

        Delay(DefaultDelay);

        // write this again, no idea why, but the datasheet says to
        InstructionWrite(busCtrl.Value());

        Delay(DefaultDelay);

        InstructionWrite(Instructions::ClearDisplay);

        Delay(2000); // > 1.52ms

        // write the entrymode values specified by the config struct
        InstructionWrite(entryMode.Value());
    }

    void ST7066U::Initialize()
    {
        ctrl.en = EnableSel::E1;
        InitSequence();

        if (NumChips == 2) {
            ctrl.en = EnableSel::E2;
            InitSequence();
        }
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
                if (lRow == numRows) {
                    lRow = 0;
                }
            }
        }

        // only do this if the position actually changed
        if (lRow != row || lCol != col) {
            SetCursorPos(lRow, lCol);
        }
    }


    void ST7066U::SetCursorStyle(CursorStyle style)
    {

    }

    void ST7066U::SetCursorBlink(bool shouldBlink)
    {

    }

    void ST7066U::SetCursorPos(uint8_t row_, uint8_t col_)
    {
        if (row_ >= MaxRows) {
            row_ = MaxRows - 1;
        }

        if (col_ >= MaxCols) {
            col_ = MaxCols - 1;
        }

        // check to see if we switched from e1 to e2.
        // In this check, row = current row and row_ = row we wish to move to.
        if (NumChips == 2) {
            // possible row numbers are:
            // 0 (0b00) - e1
            // 1 (0b01) - e1
            // 2 (0b10) - e2
            // 3 (0b11) - e2
            // If moving from e1 to e2 or from e2 to e1, we just need to
            // look at bit 1, bit 0 is irrelevant
            if ((row & 2) != (row_ & 2)) {
                // if current row bit 1 is non-zero, it means we're on
                // lines 2 or 3, which means e2, and we're switching to e1
                // otherwise, we're switching from e1 to e2.
                // Either way, disable the cursor on the current chip, then
                // enable it on the other chip
                ctrl.en = (row & 2) ? EnableSel::E2 : EnableSel::E1;
                DisableCursor();
                ctrl.en++;
                EnableCursor();
            }
        }

        DDRAMCtrl[SetDDRAM::Address] = RAMOffsets[row_] + col_;

        if (InstructionWrite(DDRAMCtrl.Value())) {
            row = row_;
            col = col_;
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
        // characters we can can only have at most 2 lines for a single chip
        // (i.e. 21x2 to 40x2). However, there does exist larger displays
        // such as 40x4. In these cases, the display is actually 2 chips
        // mulitplexed together. Lines 1 & 2 go to the first chip's bank 0
        // and 1, and lines 3 & 4 go the second chip's bank 0 & 1 so the
        // default offsets work here
    }

    bool ST7066U::BusTransfer(uint8_t& data)
    {
        if (config.busMode == BusMode::_8Bit) {
            return Transfer(data, ctrl);
        }

        bool ok = true;

        BitField<uint8_t> dataView;

        // 4-bit: nibbles travel on D7..D4. I would use BitFields here, but
        // that actually makes the code _more_ confusing
        uint8_t transferData = data & 0xf0;
        ok &= Transfer(transferData, ctrl);
        dataView[Shared::HighNib] = transferData >> 4;

        transferData = data << 4;
        ok &= Transfer(transferData, ctrl);
        dataView[Shared::LowNib] = transferData >> 4;

        data = dataView.Value();

        return ok;
    }


    bool ST7066U::InstructionRead(uint8_t& rb)
    {
        ctrl.rs = CommandType::Instruction;
        ctrl.rw = RW::Read;
        return BusTransfer(rb);
    }

    bool ST7066U::InstructionWrite(uint8_t byte)
    {
        ctrl.rs = CommandType::Instruction;
        ctrl.rw = RW::Write;
        return BusTransfer(byte);
    }

    bool ST7066U::DataRead(uint8_t& rb)
    {
        ctrl.rs = CommandType::Data;
        ctrl.rw = RW::Read;
        return BusTransfer(rb);
    }

    bool ST7066U::DataWrite(uint8_t byte)
    {
        ctrl.rs = CommandType::Data;
        ctrl.rw = RW::Write;
        return BusTransfer(byte);
    }

    void ST7066U::Delay(uint32_t usec) {
        if (delayFn) {
            delayFn(usec);
        }
    }

}
/**
 * @file ST7066U.hpp
 * @author Adam Jackson (contact@adamjackson.com)
 * @brief The ST7066U is an HD44780 compatible controller used for driving LCD
 * displays. This driver provides a simple access wrapper around the control
 * registers.
 *
 * @version 1.0
 * @date 2026-11-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <mmio/chips/ParallelChip.hpp>
#include <mmio/MMIO.hpp>
#include <sys/types.h>

namespace MMIO::Chips::Sitronix::ST7066U
{
    static constexpr uint8_t MaxRows = 4;
    static constexpr uint8_t MaxCols = 40;
    static constexpr uint8_t MaxCharsPerChip = 80;

    // include this in the ctx that is passed to the ST7066U
    struct ControlPins
    {
        uint8_t rs : 1 = 0; // 1 = instruction, 0 = data
        uint8_t rw : 1 = 0; // 1 = read, 0 = write
        uint8_t e1 : 1 = 0;
        uint8_t e2 : 1 = 0; // not used on single-controller displays
    };

    // static commands that have no modifications. These are always the same
    struct Instructions
    {
        static constexpr uint8_t ClearDisplay   = 0b0000'0001;
        static constexpr uint8_t ReturnHome  = 0b0000'0010;
    };

    struct Shared
    {
        static constexpr Field<ReadWrite, 7, 0> Data{};
        static constexpr Field<ReadWrite, 7, 4> HighNib{};
        static constexpr Field<ReadWrite, 3, 0> LowNib{};
    };

    enum CursorStyle
    {
        Line,
        Block
    };

    namespace EntryModeSet
    {
        enum CursorDir
        {
            Right,
            Left
        };

        enum DispShift
        {
            Off,
            On
        };

        struct EntryModeSet
        {
            // the starting point of the command to be modified. Write this
            // into the bitfield before modifying it.
            static constexpr uint16_t Base = 0b0000'0100;

            static constexpr Field<ReadWrite, 1> CursorDirection{};
            static constexpr Field<ReadWrite, 0> ShiftDisplay{};

        };
    }

    struct DisplayControl
    {
        static constexpr uint16_t Base = 0b0000'1000;
        static constexpr Field<ReadWrite, 2> DisplayOn{};
        static constexpr Field<ReadWrite, 1> CursorOn{};
        static constexpr Field<ReadWrite, 0> CursorBlink{};
    };

    namespace CursorControl
    {
        enum CursorSetting
        {
            ShiftCursorLeft = 0b00,
            ShiftCursorRight = 0b01,
            ShiftDispAndCursorLeft = 0b10,
            ShiftDispAndCursorRight = 0b11
        };

        struct CursorControl
        {
            static constexpr uint16_t Base = 0b0001'0000;
            static constexpr Field<ReadWrite, 3, 2> Setting{};
        };
    }


    namespace FunctionSet
    {

        enum LineSet
        {
            One,
            Two
        };

        enum FontMode
        {
            Mode5x8,
            Mode5x11
        };

        struct FunctionSet
        {
            static constexpr uint16_t Base = 0b0010'0000;

            static constexpr Field<ReadWrite, 4> BusMode{};
            static constexpr Field<ReadWrite, 3> NumLines{};
            static constexpr Field<ReadWrite, 2> FontMode{};
        };
    }

    struct SetCGRAM
    {
        static constexpr uint16_t Base = 0b0100'0000;
        static constexpr Field<ReadWrite, 5, 0> Address{};
    };

    struct SetDDRAM
    {
        static constexpr uint16_t Base = 0b1000'0000;
        static constexpr Field<ReadWrite, 6, 0> Address{};

        // /**
        //  * @brief calculates the offset for a given row/column combination. This
        //  * calculation gets a little hairy because it's entirely dependent on
        //  * how many rows/columns there are in the display.
        //  *
        //  * For instance, a single ST7066U controller can manipulate up to 80
        //  * characters.
        //  *
        //  * This could mean 80x1 or 40x2 at most. But there can be less characters
        //  * per line. Such as 16x2, or 16x4, or 20x4.
        //  *
        //  * The key takeaway here is that internally, there really isn't any
        //  * "rows" or "columns". It's basically just contiguous memory starting
        //  * at 0x00.
        //  *
        //  * @param row
        //  * @param col
        //  * @return uint8_t
        //  */
        // template <uint8_t DispRows, uint8_t DispCols>
        // static uint8_t GetOffset(uint8_t row, uint8_t col)
        // {
        //     if (DispRows * DispCols > MaxCharsPerChip) {
        //          uint8_t offset = col;
        //          if (row & 1) { // rows 1 & 3
        //             offset += 0x40;
        //          }

        //          return offset;
        //     }
        //     else {
        //         return row * DispRows + col;
        //     }
        // }
    };

    struct Status
    {
        static constexpr uint16_t Base = 0b0000'0000;
        static constexpr Field<ReadWrite, 7> Busy{};
        static constexpr Field<ReadWrite, 6, 0> Address{};
    };

    enum BusMode {
        _4Bit,
        _8Bit
    };
    // struct WriteRAM
    // {
    //     static constexpr uint16_t Base = 0b0000'0000;
    //     static constexpr Field<ReadWrite, 7, 0> Data{};
    // };

    // struct ReadRAM
    // {
    //     static constexpr uint16_t Base = 0b0000'0000;
    //     static constexpr Field<ReadWrite, 7, 0> Data{};
    // };

    struct ST7066UConfig
    {
        using FontMode = FunctionSet::FontMode;
        using CursorSetting = CursorControl::CursorSetting;
        using CursorDir = EntryModeSet::CursorDir;
        using DispShift = EntryModeSet::DispShift;

        BusMode busMode = BusMode::_4Bit;
        FontMode fontMode = FontMode::Mode5x8;
        CursorStyle cursorStyle = CursorStyle::Block;
        bool displayOn = 1;
        CursorDir cursorDir = CursorDir::Right;
        DispShift shiftDisplay = DispShift::Off;
        CursorSetting cursorSetting = CursorSetting::ShiftCursorRight;
    };

    class ST7066U : public ParallelChip<ControlPins>
    {
        using FunctionSet = FunctionSet::FunctionSet;
        using CursorControl = CursorControl::CursorControl;
        using EntryModeSet = EntryModeSet::EntryModeSet;

    public:

        ST7066U(uint8_t rows_, uint8_t cols_, ST7066UConfig& config_);

        void Initialize();

        /**
        * @brief Clears the screen and moves to 0,0
        */
        bool ClearDisplay();

        bool EnableCursor();

        bool DisableCursor();

        void Put(char c);

        /**
         * @brief Reads the character at the current cursor position
         *
         * @return char
         */
        char Get();

        /**
         * @brief Reads the character at the specified cursor position
         *
         * @param row
         * @param col
         * @return char
         */
        char Get(uint8_t row, uint8_t col);

        void SetCursorStyle(CursorStyle style);

        void SetCursorBlink(bool shouldBlink);

        /**
         * @brief Set the Cursor Position to a specified row and column.
         * If the row/column passed here is outside the maximum allowed, it will
         * clamp to the max
         *
         * @param row
         * @param col
         */
        void SetCursorPos(uint8_t row, uint8_t col);

    private:
        ControlPins ctrl; // just flags, not the actual pin numbers

        BitField<uint8_t> clearDisplay;
        BitField<uint8_t> returnHome;
        BitField<uint8_t> entryMode;
        BitField<uint8_t> dispCtrl;
        BitField<uint8_t> cursorCtrl;
        BitField<uint8_t> busCtrl;
        BitField<uint8_t> CGRAMCtrl;
        BitField<uint8_t> DDRAMCtrl;

        ST7066UConfig& config;

        uint8_t NumChips = 1;

        uint8_t numRows;
        uint8_t numCols;

        uint8_t row;
        uint8_t col;

        BusMode mode;

        uint8_t RAMOffsets[4] = {
            0x00,
            0x40,
            0x00,
            0x40
        };

        /**
         * @brief The RAM for the chip splits into 2 banks:
         * Bank 0: 0x00 - 0x27 (first 40 characters)
         * Bank 1: 0x40 - 0x67 (second 40 characters)
         *
         * The actual offsets are determined by number of rows and columns
         * per row.
         *
         * Since the display can only show a max of 80 characters, the typical
         * configurations are 16x2, 20x2, 16x4, 20x4 and 40x2. In the 16x2, 20x2
         * and 40x2 cases, it just uses bank 0 for the first line, and bank 1
         * for the second line. In the 16x4 and 20x4, lines 1 & 3 use bank0, and
         * lines 2 & 4 use bank1. 40x4 is a special case because it uses 2 chips
         * that are mutliplexed. So it really only uses 2 banks, but it goes to
         * 2 separate chips
         * @param rows
         * @param cols
         */
        void CalcRAMOffsets(uint8_t rows, uint8_t cols);

        bool BusTransfer(uint8_t& d);

        // helpers that set the proper control bits and then forwards it to the
        // transfer function
        bool InstructionRead(uint8_t& rb);
        bool InstructionWrite(uint8_t byte);

        bool DataRead(uint8_t& rb);
        bool DataWrite(uint8_t byte);
    };

    template <uint8_t Rows, uint8_t Cols>
    class ST7066UDisplay : public ST7066U
    {
        static_assert(Rows > 0, "ST7066U Must have at least 1 row");
        static_assert(Rows <= MaxRows, "ST7066U Can only support a max of 4 rows");
        static_assert(Cols > 0, "ST7066U Must have at least 1 column");
        static_assert(Cols <= MaxCols, "ST7066U Can only support a max of 40 columns");
    public:
        explicit ST7066UDisplay(ST7066UConfig& cfg) : ST7066U(Rows, Cols, cfg) {}
    };
}
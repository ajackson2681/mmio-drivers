#pragma once

#include <stdint.h>
#include <mmio/MMIO.hpp>

using namespace MMIO;

template <typename T>
class ParallelChip
{

public:
    /**
     * @brief ctx should include the pin mappings for each of the data bits.
     * The control pins should still be a part of this mapping, but how to set
     * them is controlled by the ctrlPins definition.
     *
     * Control pins are defined by the struct passed into this template since
     * there are different types of Parallel chip such as Intel 8080, Motorolla
     * 6800, or Parallel RGB, and can differ in their functionality.
     *
     * For example, the Motorolla 6800 interface has register select (RS), R/W
     * (read/write), and E (enable), whereas the Intel 8080 interface has
     * separate read/write stobe lines, and then a chip select. While these both
     * have the same number of pins, they perform different things, so each
     * driver should define what the control pins do/how they should be set.
     *
     */
    using TransferFn = bool (*)(void* ctx, uint8_t& data, T ctrlPins);

    explicit ParallelChip() {};

    void SetTransferFn(TransferFn transferFn_, void* ctx_)
    {
        transferFn = transferFn_;
        ctx = ctx_;
    }

protected:
    bool Transfer(uint8_t& data_, T ctrlPins)
    {
        return transferFn && transferFn(ctx, data_, ctrlPins);
    }

    void* ctx = nullptr;
    TransferFn transferFn = nullptr;
};
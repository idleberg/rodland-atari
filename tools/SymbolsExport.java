// Writes every user-named address back to the symbols file, sorted by address.
// Kind: "code" if a function starts there, "reg" in a volatile (I/O) block,
// "vec" in the vector table, otherwise "data". Adapted from the arcade port's
// script of the same name.
// Usage: -postScript SymbolsExport.java re/symbols.txt
//@category Rodland

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;

public class SymbolsExport extends GhidraScript {

    private String kind(Address addr) {
        if (getFunctionAt(addr) != null) {
            return "code";
        }
        MemoryBlock b = getMemoryBlock(addr);
        if (b != null && b.isVolatile()) {
            return "reg";
        }
        return addr.getOffset() < 0x200 ? "vec" : "data";
    }

    @Override
    protected void run() throws Exception {
        Path path = Path.of(getScriptArgs()[0]);

        List<String> out = new ArrayList<>();
        for (Symbol s : currentProgram.getSymbolTable().getAllSymbols(false)) {
            Address a = s.getAddress();
            if (s.getSource() != SourceType.USER_DEFINED || !a.isMemoryAddress()) {
                continue;
            }
            if (!s.isPrimary() || !s.isGlobal()) {
                println("SymbolsExport: left out " + s.getName(true) + " at " + a +
                    ": the file has one name per address, in the global namespace");
                continue;
            }
            out.add(String.format("%08X %s %s", a.getOffset(), s.getName(), kind(a)));
        }
        Collections.sort(out);
        int n = out.size();
        out.add(0, "# address, name, kind (code, data, vec, reg). Source of truth for names; round-trips with");
        out.add(1, "# Ghidra via `mise run import` / `mise run symbols-export`. A register is at the address");
        out.add(2, "# that the game's short addresses give: FFFF8240 is $FF8240.");
        Files.write(path, out);
        println("SymbolsExport: wrote " + n + " symbols to " + path);
    }
}

// Ghidra headless script: create functions at the given addresses (if missing) and append their
// decompilation to an output file.  Args: <out.c> <hexaddr> [<hexaddr> ...]
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import java.io.*;
public class DecompAt extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    DecompInterface di = new DecompInterface(); di.openProgram(currentProgram);
    try (PrintWriter w = new PrintWriter(new FileWriter(a[0], true))) {
      for (int i = 1; i < a.length; i++) {
        Address addr = toAddr(Long.parseLong(a[i], 16));
        Function f = getFunctionAt(addr);
        if (f == null) {
          disassemble(addr);
          new CreateFunctionCmd(addr).applyTo(currentProgram);
          f = getFunctionAt(addr);
        }
        if (f == null) { w.println("// ==== FAILED @ " + a[i]); continue; }
        DecompileResults r = di.decompileFunction(f, 60, monitor);
        w.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
        w.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed " + r.getErrorMessage());
      }
    }
  }
}

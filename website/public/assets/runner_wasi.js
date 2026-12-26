(function () {
  function createWasiShim(args) {
    let mem = null;
    let stdout = "";
    let stderr = "";
    let exitCode = 0;
    const dec = new TextDecoder();
    const enc = new TextEncoder();
    const argBytes = args.map(function (a) { return enc.encode(a + "\0"); });
    const envBytes = [enc.encode("RAZUM_ENV=browser\0")];
    const vfsFiles = Object.create(null);
    const vfsDirs = Object.create(null);
    vfsDirs[""] = true;
    const openFds = Object.create(null);
    let nextFd = 4;
    const EXIT = Symbol("WASI_EXIT");

    function readStr(ptr, len) {
      return dec.decode(new Uint8Array(mem.buffer, ptr, len)).replace(/^\.?\//, "");
    }

    function writeVecSizes(list, cntPtr, bufPtr) {
      const dv = new DataView(mem.buffer);
      dv.setUint32(cntPtr, list.length, true);
      let sum = 0;
      for (let i = 0; i < list.length; i++) sum += list[i].length;
      dv.setUint32(bufPtr, sum, true);
      return 0;
    }

    function writeVecPtrs(list, ptrArr, bufPtr) {
      const dv = new DataView(mem.buffer);
      const u8 = new Uint8Array(mem.buffer);
      let off = bufPtr;
      for (let i = 0; i < list.length; i++) {
        dv.setUint32(ptrArr + i * 4, off, true);
        u8.set(list[i], off);
        off += list[i].length;
      }
      return 0;
    }

    const imports = {
      wasi_snapshot_preview1: {
        fd_write: function (fd, iovsPtr, iovsLen, nwrittenPtr) {
          const dv = new DataView(mem.buffer);
          let total = 0;
          for (let i = 0; i < iovsLen; i++) {
            const ptr = dv.getUint32(iovsPtr + i * 8, true);
            const len = dv.getUint32(iovsPtr + i * 8 + 4, true);
            const bytes = new Uint8Array(mem.buffer, ptr, len);
            if (fd === 1) stdout += dec.decode(bytes);
            else if (fd === 2) stderr += dec.decode(bytes);
            else if (openFds[fd]) {
              const entry = openFds[fd];
              const prev = vfsFiles[entry.path] || new Uint8Array(0);
              const next = new Uint8Array(prev.length + bytes.length);
              next.set(prev, 0);
              next.set(bytes, prev.length);
              vfsFiles[entry.path] = next;
            }
            total += len;
          }
          dv.setUint32(nwrittenPtr, total, true);
          return 0;
        },
        fd_read: function (fd, iovsPtr, iovsLen, nreadPtr) {
          const dv = new DataView(mem.buffer);
          if (!openFds[fd]) {
            dv.setUint32(nreadPtr, 0, true);
            return 0;
          }
          const entry = openFds[fd];
          const data = vfsFiles[entry.path] || new Uint8Array(0);
          let total = 0;
          for (let i = 0; i < iovsLen && entry.pos < data.length; i++) {
            const ptr = dv.getUint32(iovsPtr + i * 8, true);
            const len = dv.getUint32(iovsPtr + i * 8 + 4, true);
            const take = Math.min(len, data.length - entry.pos);
            new Uint8Array(mem.buffer, ptr, take).set(data.subarray(entry.pos, entry.pos + take));
            entry.pos += take;
            total += take;
          }
          dv.setUint32(nreadPtr, total, true);
          return 0;
        },
        proc_exit: function (code) {
          exitCode = code;
          throw EXIT;
        },
        args_sizes_get: function (argcPtr, argvBufSizePtr) {
          return writeVecSizes(argBytes, argcPtr, argvBufSizePtr);
        },
        args_get: function (argvPtr, argvBufPtr) {
          return writeVecPtrs(argBytes, argvPtr, argvBufPtr);
        },
        clock_time_get: function (clockId, precision, timePtr) {
          const ms = clockId === 0 ? Date.now() : Math.floor(performance.now());
          const ns = BigInt(ms) * 1000000n;
          new DataView(mem.buffer).setBigUint64(timePtr, ns, true);
          return 0;
        },
        environ_sizes_get: function (cntPtr, bufPtr) {
          return writeVecSizes(envBytes, cntPtr, bufPtr);
        },
        environ_get: function (envPtr, envBufPtr) {
          return writeVecPtrs(envBytes, envPtr, envBufPtr);
        },
        path_open: function (dirfd, dirflags, pathPtr, pathLen, oflags, rb, ri, fdflags, fdOut) {
          const path = readStr(pathPtr, pathLen);
          const creat = (oflags & 1) !== 0;
          const trunc = (oflags & 8) !== 0;
          if (!vfsFiles[path]) {
            if (!creat) return 44;
            vfsFiles[path] = new Uint8Array(0);
          } else if (trunc) {
            vfsFiles[path] = new Uint8Array(0);
          }
          const fd = nextFd++;
          openFds[fd] = { path: path, pos: 0 };
          new DataView(mem.buffer).setUint32(fdOut, fd, true);
          return 0;
        },
        fd_close: function (fd) {
          delete openFds[fd];
          return 0;
        },
        path_create_directory: function (dirfd, pathPtr, pathLen) {
          vfsDirs[readStr(pathPtr, pathLen)] = true;
          return 0;
        },
        path_unlink_file: function (dirfd, pathPtr, pathLen) {
          const path = readStr(pathPtr, pathLen);
          if (!vfsFiles[path]) return 44;
          delete vfsFiles[path];
          return 0;
        },
        path_remove_directory: function (dirfd, pathPtr, pathLen) {
          const path = readStr(pathPtr, pathLen);
          if (!vfsDirs[path]) return 44;
          delete vfsDirs[path];
          return 0;
        },
        path_rename: function (fd1, p1, l1, fd2, p2, l2) {
          const a = readStr(p1, l1);
          const b = readStr(p2, l2);
          if (!vfsFiles[a]) return 44;
          vfsFiles[b] = vfsFiles[a];
          delete vfsFiles[a];
          return 0;
        },
        path_filestat_get: function (dirfd, flags, pathPtr, pathLen, bufPtr) {
          const path = readStr(pathPtr, pathLen);
          const dv = new DataView(mem.buffer);
          if (vfsFiles[path]) {
            dv.setUint8(bufPtr + 16, 4);
            dv.setBigUint64(bufPtr + 32, BigInt(vfsFiles[path].length), true);
            return 0;
          }
          if (vfsDirs[path]) {
            dv.setUint8(bufPtr + 16, 3);
            dv.setBigUint64(bufPtr + 32, 0n, true);
            return 0;
          }
          return 44;
        }
      }
    };

    return {
      imports: imports,
      EXIT: EXIT,
      setMemory: function (m) { mem = m; },
      result: function () { return { stdout: stdout, stderr: stderr, exitCode: exitCode }; }
    };
  }

  window.createWasiShim = createWasiShim;
})();

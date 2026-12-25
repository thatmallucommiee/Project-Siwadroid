use oozextract::Extractor;
use std::io::{self, Read, Write};
use std::panic::{catch_unwind, AssertUnwindSafe};

const MAX_INPUT: usize = 16 * 1024 * 1024;
const MAX_OUTPUT: usize = 256 * 1024 * 1024;

fn read_header(input: &mut impl Read, header: &mut [u8; 8]) -> io::Result<bool> {
    let mut read = 0usize;
    while read < header.len() {
        match input.read(&mut header[read..])? {
            0 if read == 0 => return Ok(false),
            0 => return Err(io::Error::new(io::ErrorKind::UnexpectedEof, "partial request header")),
            count => read += count,
        }
    }
    Ok(true)
}

fn main() -> io::Result<()> {
    let stdin = io::stdin();
    let stdout = io::stdout();
    let mut input = stdin.lock();
    let mut output = stdout.lock();

    loop {
        let mut header = [0u8; 8];
        if !read_header(&mut input, &mut header)? {
            break;
        }
        let input_len = u32::from_le_bytes(header[0..4].try_into().unwrap()) as usize;
        let output_len = u32::from_le_bytes(header[4..8].try_into().unwrap()) as usize;
        if input_len < 2 || input_len > MAX_INPUT || output_len == 0 || output_len > MAX_OUTPUT {
            output.write_all(&(-1i32).to_le_bytes())?;
            output.flush()?;
            return Err(io::Error::new(io::ErrorKind::InvalidData, "request exceeds decoder limits"));
        }

        let mut stored = vec![0u8; input_len];
        input.read_exact(&mut stored)?;
        let mut decoded = vec![0u8; output_len];
        let result = catch_unwind(AssertUnwindSafe(|| {
            let mut extractor = Extractor::new();
            extractor.read_from_slice(&stored, &mut decoded)
        }));

        match result {
            Ok(Ok(written)) if written == output_len => {
                output.write_all(&0i32.to_le_bytes())?;
                output.write_all(&decoded)?;
            }
            Ok(Ok(_)) => output.write_all(&(-2i32).to_le_bytes())?,
            Ok(Err(_)) => output.write_all(&(-3i32).to_le_bytes())?,
            Err(_) => output.write_all(&(-4i32).to_le_bytes())?,
        }
        output.flush()?;
    }
    Ok(())
}

//
// stkfileread.cpp
//
// ACRSynth: replacement for STK src/FileRead.cpp (thestk/stk 6aacd35) with the
// same class interface (FileRead.h unchanged). Instead of fopen() it serves the
// STK RAW files (16-bit big-endian, mono) embedded in the program
// (stkrawwaves.cpp); the directory part of the file name is ignored. Other file
// types (WAV, AIFF, SND, MAT) are not supported: the bare-metal kernel has no
// file access for STK.
//
// The member fd_ stays 0; dataOffset_ holds the index of the embedded rawwave
// plus one (0 = no file open).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cstdint>
#include <cstring>

#include "FileRead.h"

#include "synth/stk/stkrawwaves.h"

namespace stk
{

FileRead ::FileRead()
	: fd_(0), byteswap_(false), wavFile_(false), fileSize_(0), dataOffset_(0), channels_(0), dataType_(0), fileRate_(0.0)
{
}

FileRead ::FileRead(std::string fileName, bool typeRaw, unsigned int nChannels, StkFormat format, StkFloat rate)
	: fd_(0), byteswap_(false), wavFile_(false), fileSize_(0), dataOffset_(0), channels_(0), dataType_(0), fileRate_(0.0)
{
	open(fileName, typeRaw, nChannels, format, rate);
}

FileRead ::~FileRead()
{
}

void FileRead ::close(void)
{
	dataOffset_ = 0;
	wavFile_ = false;
	fileSize_ = 0;
	channels_ = 0;
	dataType_ = 0;
	fileRate_ = 0.0;
}

bool FileRead ::isOpen(void)
{
	return dataOffset_ != 0;
}

void FileRead ::open(std::string fileName, bool typeRaw, unsigned int nChannels, StkFormat format, StkFloat rate)
{
	close();

	const size_t nSlash = fileName.find_last_of("/\\");
	const std::string Name = nSlash == std::string::npos ? fileName : fileName.substr(nSlash + 1);

	for (unsigned i = 0; i < StkRawwaveCount; ++i)
	{
		if (Name != StkRawwaves[i].Name)
			continue;

		if (!typeRaw || nChannels != 1 || format != STK_SINT16)
		{
			oStream_ << "FileRead::open: only mono 16-bit RAW files are embedded (" << fileName << ")";
			handleError(StkError::FILE_UNKNOWN_FORMAT);
			return;
		}

		dataOffset_ = i + 1;
		channels_ = 1;
		dataType_ = STK_SINT16;
		fileRate_ = rate;
		byteswap_ = true; // big-endian data, read byte by byte
		fileSize_ = (StkRawwaves[i].End - StkRawwaves[i].Begin) / 2;
		return;
	}

	oStream_ << "FileRead::open: rawwave not embedded (" << fileName << ")";
	handleError(StkError::FILE_NOT_FOUND);
}

void FileRead ::read(StkFrames& buffer, unsigned long startFrame, bool doNormalize)
{
	if (dataOffset_ == 0)
	{
		oStream_ << "FileRead::read: a file is not open!";
		Stk::handleError(StkError::WARNING);
		return;
	}

	unsigned long nFrames = buffer.frames();
	if (nFrames == 0 || buffer.channels() != channels_ || startFrame >= fileSize_)
	{
		oStream_ << "FileRead::read: invalid buffer or start frame";
		Stk::handleError(StkError::FUNCTION_ARGUMENT);
		return;
	}

	if (startFrame + nFrames > fileSize_)
		nFrames = fileSize_ - startFrame;

	const unsigned char* pData = StkRawwaves[dataOffset_ - 1].Begin + startFrame * 2;
	const StkFloat nGain = doNormalize ? 1.0 / 32768.0 : 1.0;
	for (unsigned long i = 0; i < nFrames; ++i)
	{
		const int16_t nSample = static_cast<int16_t>(pData[i * 2] << 8 | pData[i * 2 + 1]);
		buffer[i] = nSample * nGain;
	}

	buffer.setDataRate(fileRate_);
}

} // namespace stk

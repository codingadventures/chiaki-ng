// Private Linux lab probes. Enabled only by the test launcher.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>
#include <libavutil/frame.h>

static void lab_decoded(ChiakiFfmpegDecoder *d, AVFrame *frame, int discarded)
{
	if(!d->lab_mode) return;
	const uint64_t now = chiaki_time_now_monotonic_us();
	const int w = frame->width, h = frame->height;
	const unsigned number = ++d->lab_count;
	int mad = -1;
	AVFrame *tmp = NULL, *src = frame;
	const char *capture = getenv("CHIAKI_LAB_CAPTURE");
	const bool save = capture && number == 180;
	if(d->lab_mode == 2 || save)
	{
		if(frame->hw_frames_ctx)
		{
			tmp = av_frame_alloc();
			if(!tmp || av_hwframe_transfer_data(tmp, frame, 0) < 0)
				goto done;
			src = tmp;
		}
		const AVPixFmtDescriptor *fmt = av_pix_fmt_desc_get(src->format);
		if(!fmt || fmt->flags & (AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_BE | AV_PIX_FMT_FLAG_HWACCEL)
			|| fmt->comp[0].plane || fmt->comp[0].offset || !src->data[0] || w < 96 || h < 54)
			goto done;
		const int step = fmt->comp[0].step;
		const int shift = fmt->comp[0].shift + fmt->comp[0].depth - 8;
		if((step != 1 && step != 2) || shift < 0 || shift > 8) goto done;
		unsigned sad = 0;
		for(int y=0; y<54; y++)
		{
			const uint8_t *row = src->data[0] + ((2*y+1)*h/108)*src->linesize[0];
			for(int x=0; x<96; x++)
			{
				const uint8_t *p = row + ((2*x+1)*w/192)*step;
				int luma = step == 1 ? *p : (p[0] | p[1]<<8) >> shift;
				unsigned char *prev = &d->lab_prev[y*96+x];
				sad += abs(luma - *prev);
				*prev = luma;
			}
		}
		if(d->lab_w == w && d->lab_h == h && d->lab_last == number-1)
			mad = (int)(sad * 1000ULL / (96*54));
		d->lab_w = w; d->lab_h = h; d->lab_last = number;
		if(save)
		{
			FILE *fp = fopen(capture,"wbx");
			if(fp)
			{
				fprintf(fp,"P5\n%d %d\n255\n", w,h);
				for(int y=0; y<h; y++)
				{
					const uint8_t *p = src->data[0] + y*src->linesize[0];
					if(step == 1) fwrite(p,1,w,fp);
					else for(int x=0; x<w; x++,p+=2) fputc((p[0] | p[1]<<8) >> shift,fp);
				}
				fclose(fp);
			}
			else perror("lab capture");
		}
	}
done:
	av_frame_free(&tmp);
	fprintf(stderr,"LAB frame %llu %lld %d %d %d %d %llu\n",
		(unsigned long long)now,(long long)frame->pts,w,h,mad,discarded,
		(unsigned long long)(chiaki_time_now_monotonic_us()-now));
}

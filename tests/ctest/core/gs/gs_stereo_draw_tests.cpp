// SPDX-License-Identifier: GPL-3.0+
#include "gs_hw_draw_harness.h"
#include "GS/Renderers/HW/GSDrawRow.h"
#include "GS/Renderers/HW/GSTextureCache.h"
#include <array>

using namespace GSHWDrawHarness;

namespace
{
	class GSStereoDraw : public Fixture
	{
	protected:
		void SetUp() override
		{
			Fixture::SetUp();
			GSConfig.StereoMode = GSStereoMode::HalfSideBySide;
			GSConfig.StereoPackedEnable = true;
			GSConfig.StereoPackedMonoFullscreen = false;
			GSConfig.StereoUiDetectMode = 0;
			GSConfig.StereoFeedbackLoopFix = 0;
		}
		void DrawScene(unsigned n = 0)
		{
			Packet p;
			Environment(p, 0x40, PSMCT32);
			GIFReg r = {};
			r.ZBUF.ZBP = 0x100;
			r.ZBUF.PSM = PSMZ32 & 0xf;
			p.Reg(GIF_A_D_REG_ZBUF_1, r);
			r = {};
			r.TEST.ZTE = 1;
			r.TEST.ZTST = ZTST_GEQUAL;
			p.Reg(GIF_A_D_REG_TEST_1, r);
			r = {};
			r.RGBAQ.R = 128;
			r.RGBAQ.G = 64;
			r.RGBAQ.A = 128;
			r.RGBAQ.Q = 1;
			p.Reg(GIF_A_D_REG_RGBAQ, r);
			const int x = (32 + static_cast<int>(n % 4)) * 16;
			p.Vertex(x, 32 * 16, 10000 + n, 0, 0);
			p.Vertex(x + 64 * 16, 32 * 16, 1000000 + n, 0, 0);
			p.Vertex(x, 96 * 16, 500000 + n, 0, 0);
			GIFRegPRIM prim = {};
			prim.PRIM = GS_TRIANGLELIST;
			p.Send(*m_gs, prim);
			m_gs->FinishDraw();
		}
		void DrawSuppressedEffect()
		{
			Packet p;
			Environment(p, 0x40, PSMCT32);
			Texture(p, 0x2000, PSMCT32);
			p.Vertex(32 * 16, 32 * 16, 0, 0, 0);
			p.Vertex(96 * 16, 96 * 16, 0, 1024, 1024);
			GIFRegPRIM prim = {};
			prim.PRIM = GS_SPRITE;
			prim.TME = 1;
			prim.FST = 1;
			p.Send(*m_gs, prim);
			m_gs->FinishDraw();
		}
		void TearDown() override
		{
			GSDrawRows::s_mode = GSDrawRows::Mode::On;
			GSDrawRows::s_stats = false;
			GSDrawRows::stats = {};
			Fixture::TearDown();
		}
	};

	class StereoCopyDevice : public CaptureDevice
	{
	public:
		struct Copy
		{
			GSVector4 source, dest;
		};
		std::vector<Copy> copies;
		struct Download
		{
			GSTexture* texture;
			GSVector4i source;
		};
		std::vector<Download> downloads;
		class DownloadTexture : public GSDownloadTexture
		{
			std::vector<Download>& m_records;
			std::vector<u8> m_buffer;

		public:
			DownloadTexture(u32 width, u32 height, GSTexture::Format format, std::vector<Download>& records)
				: GSDownloadTexture(width, height, format)
				, m_records(records)
				, m_buffer(GetBufferSize(width, height, format))
			{
			}
			void DoCopyFromTexture(const GSVector4i& dst, GSTexture* source, const GSVector4i& src,
				u32 level, bool transfer_pitch) override
			{
				m_records.push_back({source, src});
				m_current_pitch = GetTransferPitch(transfer_pitch ? static_cast<u32>(dst.width()) : m_width, 1);
				m_needs_flush = false;
			}
			bool Map(const GSVector4i&) override
			{
				m_map_pointer = m_buffer.data();
				return true;
			}
			void Unmap() override { m_map_pointer = nullptr; }
			void Flush() override {}
#ifdef PCSX2_DEVBUILD
			void SetDebugName(std::string_view) override {}
#endif
		};
		std::unique_ptr<GSDownloadTexture> CreateDownloadTexture(u32 width, u32 height, GSTexture::Format format) override
		{
			return std::make_unique<DownloadTexture>(width, height, format, downloads);
		}

		void DoStretchRect(GSTexture*, const GSVector4& src, GSTexture*, const GSVector4& dst,
			ShaderConvertSelector, Filter) override
		{
			copies.push_back({src, dst});
		}
	};

	class GSStereoPresentationDraw : public GSStereoDraw
	{
		std::unique_ptr<CaptureDevice> NewDevice() override { return std::make_unique<StereoCopyDevice>(); }
	};
} // namespace

TEST_F(GSStereoDraw, EveryOutputModeProducesTwoEyesAtFractionalAndWholeScales)
{
	for (const auto mode : {GSStereoMode::HalfSideBySide, GSStereoMode::FullSideBySide,
			 GSStereoMode::HalfTopAndBottom, GSStereoMode::FullTopAndBottom, GSStereoMode::DisplayXR})
	{
		for (float scale : {0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 2.0f, 6.0f})
		{
			SCOPED_TRACE(testing::Message() << "mode=" << static_cast<int>(mode) << " scale=" << scale);
			GSConfig.StereoMode = mode;
			GSConfig.StereoDisplayXRReady = true;
			GSConfig.UpscaleMultiplier = scale;
			BringUp();
			DrawScene();
			ASSERT_GT(m_device->m_draws, 0u);
			EXPECT_EQ(m_device->m_instances, 2u);
			EXPECT_GT(m_device->m_cb_vs.stereo_params.w, 0);
			const auto& left = m_device->m_cb_ps.StereoScissorLeft;
			const auto& right = m_device->m_cb_ps.StereoScissorRight;
			EXPECT_GT(left.z, left.x);
			EXPECT_GT(right.z, right.x);
			EXPECT_LE(left.z, m_device->m_target_size.x / 2);
			EXPECT_GE(right.x, m_device->m_target_size.x / 2);
			EXPECT_EQ(right.x - left.x, m_device->m_target_size.x / 2);
			g_gs_renderer->Destroy();
			g_gs_renderer.reset();
			g_gs_device->Destroy();
			g_gs_device.reset();
		}
	}
}

TEST_F(GSStereoDraw, CachedDerivationStillAppliesCurrentDepthAndEyePolicy)
{
	GSDrawRows::s_mode = GSDrawRows::Mode::On;
	GSDrawRows::s_stats = true;
	GSDrawRows::stats = {};
	BringUp();
	for (unsigned n = 0; n < 32; n++)
	{
		DrawScene(n);
		EXPECT_EQ(m_device->m_instances, 2u);
		EXPECT_GT(m_device->m_cb_vs.stereo_params.x, 0);
	}
	EXPECT_GT(GSDrawRows::stats.hits, 0u);
	for (const float convergence : {80.0f, 1000.0f, 0.0f, 20.0f})
	{
		SCOPED_TRACE(convergence);
		const auto old = GSConfig;
		GSConfig.StereoSeparation = 37;
		GSConfig.StereoConvergence = convergence;
		GSConfig.StereoDominantEye = GSStereoDominantEye::Right;
		m_gs->UpdateSettings(old);
		DrawScene(33);
		EXPECT_FLOAT_EQ(m_device->m_cb_vs.stereo_params.x, 0.037f);
		EXPECT_FLOAT_EQ(m_device->m_cb_vs.stereo_params.y, convergence * convergence * 50);
		EXPECT_FLOAT_EQ(m_device->m_cb_vs.stereo_params.w, 3);
		EXPECT_EQ(m_device->m_instances, 2u);
	}
}

TEST_F(GSStereoDraw, DerivedAndCachedStereoCommandsAreEquivalent)
{
	struct Command
	{
		GSHWDrawConfig::VSConstantBuffer vs;
		GSHWDrawConfig::PSConstantBuffer ps;
		GSVector4i scissor, drawarea;
		u32 instances;
	};
	for (float scale : {0.25f, 0.75f, 1.0f, 2.0f})
	{
		GSConfig.UpscaleMultiplier = scale;
		std::vector<Command> reference;
		for (auto mode : {GSDrawRows::Mode::Off, GSDrawRows::Mode::On, GSDrawRows::Mode::Check})
		{
			GSDrawRows::s_mode = mode;
			GSDrawRows::s_stats = true;
			GSDrawRows::stats = {};
			BringUp();
			for (unsigned n = 0; n < 32; n++)
			{
				DrawScene(n);
				Command command{m_device->m_cb_vs, m_device->m_cb_ps, m_device->m_scissor, m_device->m_drawarea, m_device->m_instances};
				if (mode == GSDrawRows::Mode::Off)
					reference.push_back(command);
				else
				{
					SCOPED_TRACE(testing::Message() << "scale=" << scale << " draw=" << n);
					EXPECT_EQ(command.vs, reference[n].vs);
					EXPECT_EQ(command.ps, reference[n].ps);
					EXPECT_TRUE(command.scissor.eq(reference[n].scissor));
					EXPECT_TRUE(command.drawarea.eq(reference[n].drawarea));
					EXPECT_EQ(command.instances, reference[n].instances);
				}
			}
			if (mode != GSDrawRows::Mode::Off)
				EXPECT_GT(GSDrawRows::stats.hits, 0u);
			EXPECT_EQ(GSDrawRows::stats.check_mismatches, 0u);
			EXPECT_EQ(GSDrawRows::stats.prep_mismatches, 0u);
			g_gs_renderer->Destroy();
			g_gs_renderer.reset();
			g_gs_device->Destroy();
			g_gs_device.reset();
		}
	}
}

TEST_F(GSStereoDraw, FeedbackSuppressionStillPopulatesBothEyesWithoutOptionalShadowFixes)
{
	GSConfig.StereoFeedbackLoopFix = 1;
	GSConfig.StereoRequireRtaCorrection = false;
	GSConfig.StereoFixStencilShadows1 = false;
	GSConfig.StereoFixStencilShadows2 = false;
	BringUp();
	DrawSuppressedEffect();
	ASSERT_GT(m_device->m_draws, 0u);
	EXPECT_EQ(m_device->m_instances, 2u);
	EXPECT_FLOAT_EQ(m_device->m_cb_vs.stereo_params.x, 0);
}

TEST_F(GSStereoDraw, LegacyMonoPoliciesAlsoPopulateBothEyes)
{
	GSConfig.StereoPackedEnable = false;
	GSConfig.StereoFeedbackLoopFix = 1;
	BringUp();
	DrawSuppressedEffect();
	ASSERT_GT(m_device->m_draws, 0u);
	EXPECT_EQ(m_device->m_instances, 2u);
	EXPECT_FLOAT_EQ(m_device->m_cb_vs.stereo_params.x, 0);
	EXPECT_GT(m_device->m_cb_ps.StereoScissorRight.x, m_device->m_cb_ps.StereoScissorLeft.x);
}

TEST_F(GSStereoPresentationDraw, ResizeAndPostProcessingRetainBothEyes)
{
	BringUp();
	auto& device = *static_cast<StereoCopyDevice*>(m_device);
	GSDevice::RecycledTexture source(device.CreatePackedRenderTarget(1280, 448, GSTexture::Format::Color, true));
	ASSERT_TRUE(source);
	GSTexture* inputs[3] = {source.get(), nullptr, nullptr};
	GSVector4 src[3] = {GSVector4(0, 0, 1, 1), {}, {}};
	GSVector4 dst[3] = {GSVector4(0, 0, 1280, 448), {}, {}};
	GSDevice::MergeTopBand top_band[2] = {};
	GSRegPMODE pmode = {};
	pmode.EN1 = 1;
	device.Merge(inputs, src, dst, top_band, GSVector2i(1280, 448), pmode, GSRegEXTBUF{}, 0);
	ASSERT_TRUE(device.GetCurrent()->IsPackedStereo());
	device.Resize(1920, 672);
	EXPECT_TRUE(device.GetCurrent()->IsPackedStereo());
	ASSERT_EQ(device.copies.size(), 2u);
	EXPECT_FLOAT_EQ(device.copies[0].source.x, 0);
	EXPECT_FLOAT_EQ(device.copies[0].source.z, 0.5f);
	EXPECT_FLOAT_EQ(device.copies[1].source.x, 0.5f);
	EXPECT_FLOAT_EQ(device.copies[1].source.z, 1);
	EXPECT_FLOAT_EQ(device.copies[0].dest.z, device.copies[1].dest.x);
	for (int mode : {0, 1, 2, 3, 4})
	{
		device.Interlace(device.GetCurrent()->GetSize(), 0, mode, 1, {}, 1, 0);
		EXPECT_TRUE(device.GetCurrent()->IsPackedStereo()) << mode;
	}
	device.ShadeBoost();
	EXPECT_TRUE(device.GetCurrent()->IsPackedStereo());
	device.FXAA();
	EXPECT_TRUE(device.GetCurrent()->IsPackedStereo());
}

TEST_F(GSStereoPresentationDraw, NativeReadbacksCopyTheSelectedEyeWithoutAnExtraPass)
{
	GSConfig.UpscaleMultiplier = 1;
	GSConfig.HWDownloadMode = GSHardwareDownloadMode::Enabled;
	BringUp();
	auto& device = *static_cast<StereoCopyDevice*>(m_device);
	for (u32 format : {PSMCT32, PSMCT16})
	{
		GIFRegTEX0 desc = {};
		desc.TBP0 = 0x800;
		desc.TBW = 10;
		desc.PSM = format;
		auto* target = GSTextureCache::Target::Create(desc, 640, 448, 1, GSTextureCache::RenderTarget, false);
		ASSERT_NE(target, nullptr);
		target->m_valid_rgb = target->m_valid_alpha_low = target->m_valid_alpha_high = true;
		target->m_texture->SetState(GSTexture::State::Dirty);
		for (const auto eye : {GSStereoDominantEye::Left, GSStereoDominantEye::Right})
		{
			GSConfig.StereoDominantEye = eye;
			device.copies.clear();
			device.downloads.clear();
			g_texture_cache->Read(target, GSVector4i(17, 23, 33, 27), true);
			EXPECT_TRUE(device.copies.empty());
			ASSERT_EQ(device.downloads.size(), 1u);
			EXPECT_EQ(device.downloads[0].texture, target->m_texture);
			const int origin = eye == GSStereoDominantEye::Right ? target->m_texture->GetWidth() / 2 : 0;
			EXPECT_TRUE(device.downloads[0].source.eq(GSVector4i(17 + origin, 23, 33 + origin, 27)));
		}
	}
}
